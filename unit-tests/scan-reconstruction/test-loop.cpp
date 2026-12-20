//#test:donotrun # Standalone loop closure fixture.
#include "../../common/scan/loop_graph.hpp"
#include <iostream>
#include <stdexcept>
using namespace rs_scan::closure;
int checks=0;void check(bool v,char const*name){if(!v)throw std::runtime_error(name);++checks;}
std::vector<sample> scene(){std::vector<sample> p;for(int y=-20;y<=20;y++)for(int x=-20;x<=20;x++){double a=x*.018,b=y*.018;p.push_back({{a,b,1.3+.12*std::sin(a*8)*std::cos(b*6)},rs_scan::reconstruction::unit({-.96*std::cos(a*8)*std::cos(b*6),.72*std::sin(a*8)*std::sin(b*6),1})});}return p;}
int main(){try{auto points=scene();std::vector<node> nodes;
 for(int k=0;k<=20;k++){double f=k/20.,x=.27*(1-std::cos(f*6.283185307)),y=.27*std::sin(f*6.283185307);pose actual;actual.t={x,y,0};node n;n.estimated=actual;n.estimated.t.x+=.05*f;n.estimated.t.y+=.02*f;n.time=k*1000;auto inv=inverse(actual);for(auto const&s:points)n.cloud.push_back({inv.apply(s.p),s.n});nodes.push_back(std::move(n));}
 auto original=nodes;auto corrected=correct(nodes);check(corrected.applied,corrected.status.c_str());check(!corrected.loops.empty(),"loop edge detected");check(corrected.after<corrected.before,"graph residual reduced");check(length(corrected.poses.back().t)<length(nodes.back().estimated.t)*.3,"end drift reduced");check(length(corrected.poses.front().t-nodes.front().estimated.t)<1e-12,"anchor preserved");check(length(nodes.back().estimated.t-original.back().estimated.t)<1e-12,"input trajectory unchanged");
 auto open=nodes;for(size_t i=0;i<open.size();i++)open[i].estimated.t={double(i)*.12,0,0};auto no=correct(open);check(!no.applied&&no.loops.empty(),"open path not forced closed");check(no.poses.back().t.x==open.back().estimated.t.x,"no-loop trajectory unchanged");
 auto flat=nodes;for(auto &n:flat){n.cloud.clear();for(int y=-15;y<=15;y++)for(int x=-15;x<=15;x++)n.cloud.push_back({{x*.02,y*.02,1},{0,0,-1}});}check(!correct(flat).applied,"planar false loop rejected");
 check(!correct(std::vector<node>(5)).applied,"too few keyframes safe");check(!correct(std::vector<node>(65)).applied,"memory/work bound");
 std::cout<<checks<<" loop closure checks passed\n";std::cout<<"drift_before_m="<<length(nodes.back().estimated.t)<<" drift_after_m="<<length(corrected.poses.back().t)<<"\n";return 0;
 }catch(std::exception const&e){std::cerr<<"FAILED: "<<e.what()<<'\n';return 1;}}
