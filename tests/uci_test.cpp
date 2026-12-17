#include <windows.h>
#include "../windows/uci.hpp"
#include <iostream>
#include <chrono>
using namespace chess;
int wmain(int argc,wchar_t** argv){if(argc!=5)return 4;
 for(int i=1;i<5;i++){
  auto info=std::make_shared<UciInfo>();auto ext=uciEngine(argv[i],info);std::string err;std::atomic<bool> cancel{false};auto t=Mono::now();auto result=ext(Game{},2,false,cancel,err);
  if(i==1 && (!result.move || result.cp!=30 || result.depth!=8 || info->name!="UCI Test Engine" || info->author!="Pocket Chess QA" || info->strength!="Skill 8" || !err.empty())){std::cerr<<"UCI handshake/identity/strength/search failed: "<<err<<'\n';return 2;}
  if(i>1 && (result.move || err.find("Built-in engine selected.")==std::string::npos || Mono::now()-t>std::chrono::seconds(4))){std::cerr<<"UCI fail handling incorrect: "<<err<<'\n';return 3;}
  std::cout<<"Test "<<i<<" ("<<std::chrono::duration_cast<std::chrono::milliseconds>(Mono::now()-t).count()<<" ms): "<<(err.empty()?"OK":err)<<'\n';
 }
 Session s;s.external=uciEngine(argv[4],std::make_shared<UciInfo>());s.setExternal(true);s.reset(1);for(int i=0;i<100 && s.game.played.empty();i++){s.tick();Sleep(18);}
 if(s.game.played.size()!=1 || s.usingExternal() || s.note.empty())return 5;std::cout<<"Session played a legal move with the built-in fallback.\n";
}
