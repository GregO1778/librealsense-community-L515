//#test:donotrun # Standalone fixture; run using tools/scan-export/standalone.
// License: Apache 2.0.
#include "../../common/scan/reconstruction.hpp"
#include <iostream>
#include <stdexcept>
using namespace rs_scan::reconstruction;
int checks=0;void check(bool ok,char const*name){if(!ok)throw std::runtime_error(name);++checks;}
std::vector<sample> scene(){std::vector<sample> out;for(int y=-20;y<=20;y++)for(int x=-20;x<=20;x++){double a=x*.018,b=y*.018;out.push_back({{a,b,1.3+.12*std::sin(a*8)*std::cos(b*6)},unit({-.96*std::cos(a*8)*std::cos(b*6),.72*std::sin(a*8)*std::sin(b*6),1})});}return out;}
std::vector<sample> moved(std::vector<sample> const&world,pose const&camera){std::vector<sample> out;pose inverse;for(int y=0;y<3;y++)for(int x=0;x<3;x++)inverse.r[y*3+x]=camera.r[x*3+y];inverse.t=inverse.rotate(camera.t)*-1;for(auto const&s:world)out.push_back({inverse.apply(s.p),inverse.rotate(s.n)});return out;}
int main(){try{
 auto points=scene();model m;check(m.add(points,1000),"initial frame");auto first=m.snapshot();check(first.size()>1000,"visible initial model");
 double delta[6]={.015,-.02,.01,.015,-.009,.01};pose expected=increment(delta);
 check(m.add(moved(points,expected),1100),m.state().c_str());check(length(m.camera().t-expected.t)<.002,"metric translation recovered");double rotation_error=0;for(int i=0;i<9;i++)rotation_error+=std::abs(m.camera().r[i]-expected.r[i]);check(rotation_error<.01,"rotation recovered");check(m.accepted()==2,"accepted count");
 auto saved=m.snapshot();check(!m.add(points,1050),"out of order rejected");check(m.snapshot()==saved,"rejection preserves model");check(!m.add(points,1200,7),"profile switch rejected");check(!m.add(points,5000),"long gap rejected");
 auto far=points;for(auto&s:far)s.p.x+=2;check(!m.add(far,1300),"non-overlap rejected");check(m.snapshot()==saved,"non-overlap does not pollute map");
 model plane;std::vector<sample> wall;for(int y=-20;y<=20;y++)for(int x=-20;x<=20;x++)wall.push_back({{x*.02,y*.02,1},{0,0,-1}});check(plane.add(wall,1),"first planar cloud retained");check(!plane.add(wall,101),"unconstrained planar tracking rejected");
 model tiny(250);check(tiny.add(points,1),"bounded map initialize");check(tiny.voxels().size()==250,"voxel memory cap");check(tiny.snapshot(100).size()<=600,"render cap");check(tiny.snapshot(0).empty(),"zero render cap");
 auto bad=points;for(auto&s:bad)s.p.x=std::numeric_limits<double>::quiet_NaN();check(!m.add(bad,1300),"nonfinite excluded");check(m.snapshot()==saved,"invalid data preserves map");
 check(m.add(moved(points,expected),1400),"recovery at last known view");
 for(int frame=2;frame<15;frame++){double step[6]={.001*frame,-.001*frame,.0005*frame,.002*frame,-.001*frame,.001*frame};auto pose=increment(step);check(m.add(moved(points,pose),1400+frame*100),m.state().c_str());check(length(m.camera().t-pose.t)<.004,"multi-frame trajectory");}
 model noisy;check(noisy.add(points,1),"outlier scene seed");auto outliers=moved(points,expected);for(size_t i=0;i<outliers.size();i+=5)outliers[i].p.x+=1;check(noisy.add(outliers,101),"robust to 20 percent disjoint outliers");check(length(noisy.camera().t-expected.t)<.003,"outlier translation ground truth");
 model abrupt;check(abrupt.add(points,1),"abrupt scene seed");double jump[6]={.35,0,0,0,0,0};check(!abrupt.add(moved(points,increment(jump)),101),"large rotation rejected");auto unchanged=abrupt.snapshot();check(!abrupt.add(std::vector<sample>(10),201),"insufficient depth excluded");check(abrupt.snapshot()==unchanged,"incomplete input preserves map");
 std::cout<<checks<<" reconstruction checks passed\n";return 0;
 }catch(std::exception const&e){std::cerr<<"FAILED: "<<e.what()<<"\n";return 1;}}
