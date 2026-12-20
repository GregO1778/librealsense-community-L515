// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
#include "reconstruction.hpp"
namespace rs_scan { namespace closure {
using reconstruction::pose;using reconstruction::vec;using reconstruction::sample;using reconstruction::length;
inline pose inverse(pose const&p){pose out;for(int y=0;y<3;y++)for(int x=0;x<3;x++)out.r[y*3+x]=p.r[x*3+y];out.t=out.rotate(p.t)*-1;return out;}
inline double angle(pose const&p){return std::acos(std::max(-1.,std::min(1.,(p.r[0]+p.r[4]+p.r[8]-1)/2)));}
struct node {pose estimated;std::vector<sample> cloud;double time=0;};
struct edge {size_t i,j;pose measurement;double weight=1;bool loop=false;};
struct result {std::vector<pose> poses;std::vector<edge> loops;bool applied=false;std::string status="No verified loop; original model retained";double before=0,after=0;};
inline std::array<double,6> residual(edge const&e,std::vector<pose> const&poses){auto error=inverse(e.measurement)*inverse(poses[e.i])*poses[e.j];double a=angle(error),scale=a<1e-6?.5:a/(2*std::sin(a));return{{.3*scale*(error.r[7]-error.r[5]),.3*scale*(error.r[2]-error.r[6]),.3*scale*(error.r[3]-error.r[1]),error.t.x,error.t.y,error.t.z}};}
inline double energy(std::vector<edge> const&edges,std::vector<pose> const&poses){double sum=0;for(auto const&e:edges){auto r=residual(e,poses);for(auto v:r)sum+=e.weight*v*v;}return sum;}
inline bool cholesky(std::vector<double> h,std::vector<double> b,std::vector<double>&x){size_t n=b.size();for(size_t i=0;i<n;i++)for(size_t j=0;j<=i;j++){double sum=h[i*n+j];for(size_t k=0;k<j;k++)sum-=h[i*n+k]*h[j*n+k];if(i==j){if(sum<=1e-12||!std::isfinite(sum))return false;h[i*n+j]=std::sqrt(sum);}else h[i*n+j]=sum/h[j*n+j];}std::vector<double> y(n);for(size_t i=0;i<n;i++){double sum=b[i];for(size_t j=0;j<i;j++)sum-=h[i*n+j]*y[j];y[i]=sum/h[i*n+i];}x.assign(n,0);for(size_t i=n;i-->0;){double sum=y[i];for(size_t j=i+1;j<n;j++)sum-=h[j*n+i]*x[j];x[i]=sum/h[i*n+i];}return true;}
inline bool optimize(std::vector<edge> const&edges,std::vector<pose>&poses){if(poses.size()<2||poses.size()>64)return false;size_t dimension=(poses.size()-1)*6;
 for(int iteration=0;iteration<12;iteration++){std::vector<double> h(dimension*dimension),b(dimension);
  for(auto const&e:edges){auto r=residual(e,poses);double jacobian[2][6][6]{};size_t ids[2]={e.i,e.j};
   for(int side=0;side<2;side++){size_t id=ids[side];if(!id)continue;auto original=poses[id];for(int c=0;c<6;c++){double delta[6]{};delta[c]=1e-5;poses[id]=reconstruction::increment(delta)*original;auto positive=residual(e,poses);delta[c]=-1e-5;poses[id]=reconstruction::increment(delta)*original;auto negative=residual(e,poses);poses[id]=original;for(int row=0;row<6;row++)jacobian[side][row][c]=(positive[row]-negative[row])/2e-5;}}
   for(int a=0;a<2;a++)if(ids[a])for(int c=0;c<6;c++){size_t row=(ids[a]-1)*6+c;for(int k=0;k<6;k++)b[row]-=e.weight*jacobian[a][k][c]*r[k];for(int d=0;d<2;d++)if(ids[d])for(int z=0;z<6;z++){size_t col=(ids[d]-1)*6+z;for(int k=0;k<6;k++)h[row*dimension+col]+=e.weight*jacobian[a][k][c]*jacobian[d][k][z];}}
  }
  for(size_t i=0;i<dimension;i++)h[i*dimension+i]+=1e-6;std::vector<double> step;if(!cholesky(std::move(h),std::move(b),step))return false;double largest=0;for(auto v:step){if(!std::isfinite(v))return false;largest=std::max(largest,std::abs(v));}if(largest<1e-7)return true;
  auto old=poses;double before=energy(edges,poses);bool improved=false;
  for(double scale=1;scale>=.03125;scale*=.5){poses=old;for(size_t i=1;i<poses.size();i++){double delta[6];for(int c=0;c<6;c++)delta[c]=step[(i-1)*6+c]*scale;poses[i]=reconstruction::increment(delta)*old[i];}if(energy(edges,poses)<before){improved=true;break;}}
  if(!improved){poses=old;return largest<1e-5;}
 }return true;
}
inline bool register_clouds(std::vector<sample> const&reference,std::vector<sample> const&source,pose const&hint,pose&measurement){
 reconstruction::model verifier(1);if(!verifier.add(reference,1))return false;std::vector<sample> transformed;transformed.reserve(source.size());for(auto const&s:source)transformed.push_back({hint.apply(s.p),hint.rotate(s.n)});if(!verifier.add(std::move(transformed),101)||verifier.overlap()<.65||verifier.rms()>.006)return false;auto correction=verifier.camera();if(length(correction.t)>.15||angle(correction)>.12)return false;measurement=correction*hint;return true;
}
inline result correct(std::vector<node> const&nodes){result out;for(auto const&n:nodes)out.poses.push_back(n.estimated);if(nodes.size()<10||nodes.size()>64){out.status="Loop correction needs 10 to 64 positioned keyframes";return out;}
 std::vector<edge> edges;std::vector<double> path(nodes.size());for(size_t j=1;j<nodes.size();j++){edges.push_back({j-1,j,inverse(nodes[j-1].estimated)*nodes[j].estimated,1,false});path[j]=path[j-1]+length(nodes[j].estimated.t-nodes[j-1].estimated.t);}
 // Only nearby revisits after meaningful travel; this is local, not global place recognition.
 for(size_t j=8;j<nodes.size()&&out.loops.size()<8;j++){for(size_t i=0;i+8<=j;i++){
  auto hint=inverse(nodes[i].estimated)*nodes[j].estimated;if(path[j]-path[i]<.75||length(hint.t)>.4||angle(hint)>.5)continue;
  pose measured;if(!register_clouds(nodes[i].cloud,nodes[j].cloud,hint,measured))continue;
  pose reverse;if(!register_clouds(nodes[j].cloud,nodes[i].cloud,inverse(measured),reverse))continue;auto cycle=measured*reverse;if(length(cycle.t)>.005||angle(cycle)>.01)continue;
  auto discrepancy=inverse(hint)*measured;if(length(discrepancy.t)<.015&&angle(discrepancy)<.015)continue;
  edge loop{i,j,measured,4,true};edges.push_back(loop);out.loops.push_back(loop);break;
 }}
 if(out.loops.empty())return out;out.before=energy(edges,out.poses);auto corrected=out.poses;if(!optimize(edges,corrected)){out.status="Pose graph did not converge; original model retained";return out;}out.after=energy(edges,corrected);
 if(!std::isfinite(out.after)||out.after>=out.before){out.status="No verified improvement; original model retained";return out;}
 for(size_t i=0;i<corrected.size();i++){auto change=inverse(nodes[i].estimated)*corrected[i];if(length(change.t)>.3||angle(change)>.3){out.status="Correction exceeds conservative bounds; original model retained";return out;}}
 out.poses=std::move(corrected);out.applied=true;out.status="Verified local loop correction available; compare with original model";return out;
}
}}
