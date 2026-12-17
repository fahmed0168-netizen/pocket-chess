#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <iostream>
#include "../windows/download.hpp"
#include "../windows/uci.hpp"
int wmain(int argc,wchar_t** argv){
 if(argc!=4)return 4;bool online=std::wstring(argv[1])==L"download";std::atomic<bool> cancel{false};
 auto archive=std::filesystem::path(argv[2]),out=std::filesystem::path(argv[3]);
 if(online){auto err=catalog::download(archive,cancel,[](int p,const std::wstring&){if(p%10==0){std::cout<<p<<"%\n"<<std::flush;}});if(!err.empty()){std::wcerr<<err<<"\n";return 1;}}
 auto err=catalog::unpack(archive,out);if(!err.empty()){std::wcerr<<err<<"\n";return 2;}
 auto info=std::make_shared<chess::UciInfo>();auto engine=chess::uciEngine(out.wstring(),info);std::string issue;
 chess::Game g;auto result=engine(g,2,false,cancel,issue);if(!result.move || !issue.empty()){std::cerr<<issue<<'\n';return 3;}
 g.play(result.move);result=engine(g,2,false,cancel,issue);if(!result.move || !issue.empty()){std::cerr<<issue<<'\n';return 3;}
 std::cout<<info->name<<" by "<<info->author<<" | "<<info->strength<<" | two legal moves via one worker\n";
}
