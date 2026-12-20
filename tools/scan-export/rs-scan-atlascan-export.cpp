// License: Apache 2.0.
#include "../../common/scan/atlascan_exchange.hpp"
#include <iostream>
int main(int argc,char**argv){if(argc!=2||std::string(argv[1])=="--help"){std::cout<<"Usage: rs-scan-atlascan-export COMPLETED_SCAN_DIRECTORY\nWrites native-compatible PLYs and complete attribute CSVs; retains original scan/calibration metadata.\n";return argc==2?0:2;}try{std::cout<<rs_scan::atlascan::prepare(argv[1]).dump(2)<<'\n';return 0;}catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}}
