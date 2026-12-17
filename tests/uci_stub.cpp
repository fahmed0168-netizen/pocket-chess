#include <iostream>
#include <string>
#include <windows.h>
int main(int argc,char** argv){std::string filename=argv[0];bool silent=filename.find("silent")!=std::string::npos, crash=filename.find("crash")!=std::string::npos;
 std::string s; while(std::getline(std::cin,s)){
  if(s=="uci" && !silent) std::cout<<"id name UCI Test Engine\nid author Pocket Chess QA\noption name Skill Level type spin default 20 min 0 max 20\nuciok\n"<<std::flush;
  if(s=="isready")std::cout<<"readyok\n"<<std::flush;
  if(s.rfind("go ",0)==0){if(crash)return 9;std::cout<<"info depth 8 score cp 30 nodes 650 pv e2e4 e7e5\nbestmove e2e4\n"<<std::flush;}
 }return 0;}
