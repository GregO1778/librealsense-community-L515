// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
// Experimental bounded local depth odometry and voxel surfel model. No GNSS or loop closure.
#include <array>
#include <vector>
#include <unordered_map>
#include <cmath>
#include <algorithm>
#include <limits>
#include <string>
#include <cstdint>
namespace rs_scan { namespace reconstruction {
struct vec { double x=0,y=0,z=0; vec operator+(vec b)const{return{x+b.x,y+b.y,z+b.z};} vec operator-(vec b)const{return{x-b.x,y-b.y,z-b.z};} vec operator*(double s)const{return{x*s,y*s,z*s};} };
inline double dot(vec a,vec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline vec cross(vec a,vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double length(vec a){return std::sqrt(dot(a,a));}
inline bool finite(vec a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}
inline vec unit(vec a){double n=length(a);return n>1e-10?a*(1/n):vec{};}
struct sample {vec p,n;};
struct pose {
 std::array<double,9> r{{1,0,0,0,1,0,0,0,1}}; vec t;
 vec rotate(vec p)const{return{r[0]*p.x+r[1]*p.y+r[2]*p.z,r[3]*p.x+r[4]*p.y+r[5]*p.z,r[6]*p.x+r[7]*p.y+r[8]*p.z};}
 vec apply(vec p)const{return rotate(p)+t;}
 pose operator*(pose const& b)const{pose out;for(int y=0;y<3;y++)for(int x=0;x<3;x++){out.r[y*3+x]=0;for(int k=0;k<3;k++)out.r[y*3+x]+=r[y*3+k]*b.r[k*3+x];}out.t=apply(b.t);return out;}
};
inline pose increment(double const*x){pose out;vec w{x[0],x[1],x[2]};double a=length(w);if(a>1e-12){vec v=w*(1/a);double c=std::cos(a),s=std::sin(a),d=1-c;out.r={{c+v.x*v.x*d,v.x*v.y*d-v.z*s,v.x*v.z*d+v.y*s,v.y*v.x*d+v.z*s,c+v.y*v.y*d,v.y*v.z*d-v.x*s,v.z*v.x*d-v.y*s,v.z*v.y*d+v.x*s,c+v.z*v.z*d}};}out.t={x[3],x[4],x[5]};return out;}
struct key {int x,y,z;bool operator==(key const&b)const{return x==b.x&&y==b.y&&z==b.z;}};
struct key_hash {size_t operator()(key k)const{return size_t(uint32_t(k.x)*73856093u)^size_t(uint32_t(k.y)*19349663u)^size_t(uint32_t(k.z)*83492791u);}};
inline key cell(vec p,double width){return{int(std::floor(p.x/width)),int(std::floor(p.y/width)),int(std::floor(p.z/width))};}
// Jacobi eigensolver: reject poorly constrained six-DOF geometry before solving.
inline bool solve(double a[6][6],double const*b,double*x){
 double d[6][6],v[6][6]{};for(int i=0;i<6;i++){v[i][i]=1;for(int j=0;j<6;j++)d[i][j]=a[i][j];}
 for(int it=0;it<100;it++){int p=0,q=1;double best=0;for(int i=0;i<6;i++)for(int j=i+1;j<6;j++)if(std::abs(d[i][j])>best){best=std::abs(d[i][j]);p=i;q=j;}if(best<1e-9)break;
  double theta=.5*std::atan2(2*d[p][q],d[q][q]-d[p][p]),c=std::cos(theta),s=std::sin(theta);
  double pp=d[p][p],qq=d[q][q],pq=d[p][q];d[p][p]=c*c*pp-2*s*c*pq+s*s*qq;d[q][q]=s*s*pp+2*s*c*pq+c*c*qq;d[p][q]=d[q][p]=0;
  for(int k=0;k<6;k++){if(k!=p&&k!=q){double kp=d[k][p],kq=d[k][q];d[k][p]=d[p][k]=c*kp-s*kq;d[k][q]=d[q][k]=s*kp+c*kq;}double vp=v[k][p],vq=v[k][q];v[k][p]=c*vp-s*vq;v[k][q]=s*vp+c*vq;}
 }
 double lo=d[0][0],hi=lo;for(int i=0;i<6;i++){lo=std::min(lo,d[i][i]);hi=std::max(hi,d[i][i]);x[i]=0;}if(hi<=0||lo<hi*1e-5)return false;
 for(int k=0;k<6;k++){double projection=0;for(int i=0;i<6;i++)projection+=v[i][k]*b[i];for(int i=0;i<6;i++)x[i]+=v[i][k]*projection/d[k][k];}return true;
}
struct voxel {vec p,n;unsigned observations=0;};
class model {
 std::vector<sample> reference_;std::unordered_map<key,std::vector<size_t>,key_hash> index_;
 std::unordered_map<key,voxel,key_hash> voxels_;pose camera_;double last_time_=-1;int profile_=-1;unsigned rejected_=0,accepted_=0;std::string state_="Waiting for depth";double rms_=0,overlap_=0;
 size_t capacity_;bool initialized_=false;
 void reference(std::vector<sample> const&points){reference_=points;index_.clear();for(size_t i=0;i<reference_.size();i++)index_[cell(reference_[i].p,.08)].push_back(i);}
 bool match(std::vector<sample> const&points,pose &transform){
  pose fit;double prior_rms=1e9;bool converged=false;
  for(int iteration=0;iteration<18;iteration++){
   double a[6][6]{},b[6]{},squared=0;size_t count=0;double distance=iteration<6?.12:.065;
   size_t stride=std::max<size_t>(1,(points.size()+1599)/1600);
   for(size_t i=0;i<points.size();i+=stride){auto p=fit.apply(points[i].p),n=fit.rotate(points[i].n);key k=cell(p,.08);sample const*nearest=nullptr;double best=distance*distance;
    int reach=iteration<6?2:1;for(int z=-reach;z<=reach;z++)for(int y=-reach;y<=reach;y++)for(int x=-reach;x<=reach;x++){auto found=index_.find({k.x+x,k.y+y,k.z+z});if(found==index_.end())continue;for(auto j:found->second){auto const&q=reference_[j];double delta=dot(p-q.p,p-q.p);if(delta<best&&dot(n,q.n)>.75){best=delta;nearest=&q;}}}
    if(!nearest)continue;vec normal=nearest->n;double residual=dot(normal,p-nearest->p);if(std::abs(residual)>.04)continue;vec angular=cross(p,normal);double j[6]={angular.x,angular.y,angular.z,normal.x,normal.y,normal.z};double weight=std::abs(residual)>.01?.01/std::abs(residual):1;
    for(int row=0;row<6;row++){b[row]-=weight*j[row]*residual;for(int col=0;col<6;col++)a[row][col]+=weight*j[row]*j[col];}squared+=residual*residual;++count;
   }
   overlap_=double(count)/((points.size()+stride-1)/stride);rms_=count?std::sqrt(squared/count):1;
   if(count<120||overlap_<.40){state_="Tracking lost: insufficient overlap; return to last good view";return false;}
   double delta[6];if(!solve(a,b,delta)){state_="Tracking uncertain: need corners or curved detail";return false;}
   double rotation=std::sqrt(delta[0]*delta[0]+delta[1]*delta[1]+delta[2]*delta[2]),translation=std::sqrt(delta[3]*delta[3]+delta[4]*delta[4]+delta[5]*delta[5]);
   if(!std::isfinite(rotation)||!std::isfinite(translation)||rotation>.15||translation>.15){state_="Tracking lost: motion too large; move slowly";return false;}
   fit=increment(delta)*fit;
   if(iteration>=6&&rotation<.0002&&translation<.0002&&std::abs(prior_rms-rms_)<.0001){converged=true;break;}prior_rms=rms_;
  }
  double angle=std::acos(std::max(-1.,std::min(1.,(fit.r[0]+fit.r[4]+fit.r[8]-1)/2)));
  if(!converged||rms_>.015||length(fit.t)>.20||angle>.25){state_="Tracking uncertain: frame excluded from model";return false;}
  transform=fit;return true;
 }
 void fuse(std::vector<sample> const&points){for(auto const&s:points){vec p=camera_.apply(s.p),n=camera_.rotate(s.n);auto k=cell(p,.012);auto found=voxels_.find(k);if(found==voxels_.end()){if(voxels_.size()>=capacity_)continue;voxels_[k]={p,n,1};}else{auto &v=found->second;double weight=1./(std::min(v.observations,63u)+1);v.p=v.p*(1-weight)+p*weight;v.n=unit(v.n*(1-weight)+n*weight);if(v.observations<1000000)++v.observations;}}}
public:
 explicit model(size_t capacity=300000):capacity_(capacity){}
 bool add(std::vector<sample> points,double time,int profile=0){
  if(!std::isfinite(time)||time<0||(last_time_>=0&&time<=last_time_)){state_="Rejected out-of-order depth";++rejected_;return false;}
  points.erase(std::remove_if(points.begin(),points.end(),[](sample const&s){return !finite(s.p)||!finite(s.n)||s.p.z<.15||s.p.z>6||length(s.n)<.9||length(s.p)>20;}),points.end());
  if(points.size()<200){state_="Not enough valid depth";++rejected_;return false;}
  if(initialized_&&profile!=profile_){state_="Camera profile changed; start a new scan";++rejected_;return false;}
  if(initialized_&&time-last_time_>2000){state_="Tracking gap exceeds 2 seconds; start a new scan";++rejected_;return false;}
  pose relative;
  if(initialized_&&!match(points,relative)){++rejected_;return false;}
  if(!initialized_){profile_=profile;initialized_=true;}else camera_=camera_*relative;
  last_time_=time;++accepted_;fuse(points);reference(points);state_=voxels_.size()>=capacity_?"Model capacity reached: new areas excluded":"Tracking: move slowly; keep overlapping detail";return true;
 }
 std::vector<float> snapshot(size_t maximum=60000)const{std::vector<float> out;if(!maximum)return out;size_t stride=std::max<size_t>(1,(voxels_.size()+maximum-1)/maximum),i=0;for(auto const&item:voxels_){if(i++%stride)continue;auto const&v=item.second;float confidence=std::min(1.f,v.observations/6.f);out.insert(out.end(),{float(v.p.x),float(v.p.y),float(v.p.z),1.f-confidence,.4f+.5f*confidence,.9f});}return out;}
 std::unordered_map<key,voxel,key_hash> const&voxels()const{return voxels_;}
 pose const&camera()const{return camera_;}std::string state()const{return state_;}unsigned accepted()const{return accepted_;}unsigned rejected()const{return rejected_;}double rms()const{return rms_;}double overlap()const{return overlap_;}
};
}}
