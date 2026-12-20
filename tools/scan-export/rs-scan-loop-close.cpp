// License: Apache 2.0.
#include "../../common/scan/loop_closure.hpp"
#include <iostream>
int main(int argc,char**argv){if(argc!=2||std::string(argv[1])=="--help"){std::cout<<"Usage: rs-scan-loop-close COMPLETED_SCAN_DIRECTORY\nOptional bounded local loop verification and correction; writes separate outputs, retaining original measurements and model.\n";return argc==2?0:2;}try{std::cout<<rs_scan::closure::correct_scan(argv[1]).dump(2)<<'\n';return 0;}catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}}
