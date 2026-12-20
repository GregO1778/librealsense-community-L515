//#test:donotrun # Standalone fixture helper; requires arguments; exercised by tools/scan-export/standalone.
// License: Apache 2.0. See LICENSE in the repository root.
#include "../../common/scan/gnss.hpp"
#include <iostream>
int main(int argc,char**argv){try{if(argc!=3)throw std::runtime_error("Provide new output directory and GNSS source");auto output=std::make_shared<rs_scan::session>(argv[1]);rs_scan::gnss_reader source(output,argv[2]);std::this_thread::sleep_for(std::chrono::seconds(3));source.stop();output->stop();std::cout<<output->status().dump(2)<<'\n';return output->status()["error"]==""?0:1;}catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}}
