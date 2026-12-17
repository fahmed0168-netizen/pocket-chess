#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "uci.hpp"
#include <algorithm>
#include <sstream>
#include <limits>
namespace chess {
struct Handle { HANDLE h=nullptr;~Handle(){if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);} HANDLE release(){auto old=h;h=nullptr;return old;} operator HANDLE()const{return h;} };
static std::string uci(Move m){std::string s=square(m.from)+square(m.to);if(m.prom)s+=" pnbrqk"[m.prom];return s;}
static std::string clean(std::string t){if(t.size()>120)t.resize(120);for(char& c:t)if((unsigned char)c<32)c=' ';return t;}
struct Uci {
 Handle input,output,process,thread,group;std::string buffer;const std::atomic<bool>* cancel=nullptr;
 bool cancelled() const{return cancel && cancel->load();}
 ~Uci(){if(!process.h)return;if(group.h) {TerminateJobObject(group,1);}else TerminateProcess(process,1);WaitForSingleObject(process,750);}
 bool start(const std::wstring& path){
  SECURITY_ATTRIBUTES attr{sizeof(attr),nullptr,TRUE};Handle r,w;
  if(!CreatePipe(&r.h,&input.h,&attr,8192) || !CreatePipe(&output.h,&w.h,&attr,8192))return false;
  if(!SetHandleInformation(input,HANDLE_FLAG_INHERIT,0) || !SetHandleInformation(output,HANDLE_FLAG_INHERIT,0))return false;
  group.h=CreateJobObjectW(nullptr,nullptr);if(!group.h)return false;
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|JOB_OBJECT_LIMIT_ACTIVE_PROCESS;limits.BasicLimitInformation.ActiveProcessLimit=1;
  if(!SetInformationJobObject(group,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return false;
  STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
  si.StartupInfo.hStdInput=r;si.StartupInfo.hStdOutput=w;si.StartupInfo.hStdError=w;
  SIZE_T z=0;InitializeProcThreadAttributeList(nullptr,1,0,&z);std::vector<unsigned char> attrs(z);si.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)attrs.data();
  if(!InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&z))return false;
  HANDLE inherited[]={r.h,w.h};bool ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),nullptr,nullptr)!=0;
  PROCESS_INFORMATION pi{};std::wstring cmd=L"\""+path+L"\"";auto pos=path.find_last_of(L"\\/");std::wstring cwd=pos==std::wstring::npos?L"":path.substr(0,pos);
  if(cwd.size()==2 && cwd[1]==L':')cwd+=L'\\';
  if(ok)ok=CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED|EXTENDED_STARTUPINFO_PRESENT,nullptr,cwd.empty()?nullptr:cwd.c_str(),&si.StartupInfo,&pi)!=0;
  DeleteProcThreadAttributeList(si.lpAttributeList);if(!ok)return false;
  process.h=pi.hProcess;thread.h=pi.hThread;
  if(!AssignProcessToJobObject(group,process)){TerminateProcess(process,1);return false;}
  return ResumeThread(thread)!=DWORD(-1);
 }
 bool send(const std::string& text){
  // Writes run on a separate cancellable thread. An unresponsive engine may never drain stdin.
  if(cancelled())return false;
  std::atomic<bool> done{false};bool ok=false;
  auto data=text+"\n";HANDLE gate=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!gate)return false;
  std::thread writer([&]{DWORD n=0;SetEvent(gate);ok=WriteFile(input,data.data(),(DWORD)data.size(),&n,nullptr) && n==data.size();done=true;});
  WaitForSingleObject(gate,50);CloseHandle(gate);
  auto stop=Mono::now()+std::chrono::milliseconds(240);
  while(!done && !cancelled() && Mono::now()<stop)Sleep(3);
  if(!done){if(group.h)TerminateJobObject(group,1);CancelSynchronousIo(writer.native_handle());}
  writer.join();return ok && !cancelled();
 }
 bool until(const std::string& key,int ms,std::function<void(std::string)> visit){
  auto deadline=Mono::now()+std::chrono::milliseconds(ms);
  while(!cancelled() && Mono::now()<deadline){
   auto newline=buffer.find('\n');if(newline!=std::string::npos){auto s=buffer.substr(0,newline);buffer.erase(0,newline+1);if(!s.empty() && s.back()=='\r')s.pop_back();std::istringstream words(s);std::string first;words>>first;visit(std::move(s));if(first==key)return true;continue;}
   if(buffer.size()>65536)return false;
   DWORD avail=0,n=0;if(!PeekNamedPipe(output,nullptr,0,nullptr,&avail,nullptr))return false;
   if(avail){char bytes[4096];if(!ReadFile(output,bytes,std::min<DWORD>(avail,sizeof(bytes)),&n,nullptr) || !n)return false;buffer.append(bytes,n);}
   else{if(WaitForSingleObject(process,0)==WAIT_OBJECT_0)return false;Sleep(7);}
  }return false;
 }
};
struct Opt {std::string name;int low=0,high=0;bool found=false;};
struct Backend {
 std::mutex lock;std::unique_ptr<Uci> link;Opt skill,elo;std::string limit,threads,hash,name,author,lastGame;
 int level=-1;bool warmed=false;
};
External uciEngine(std::wstring path,std::shared_ptr<UciInfo> info){return [path=std::move(path),info=std::move(info), state=std::make_shared<Backend>()](const Game& g,int l,bool analysis,const std::atomic<bool>& cancel,std::string& error){
 Result r;std::unique_lock<std::mutex> lock(state->lock,std::defer_lock);
 while(!lock.try_lock()){if(cancel)return r;Sleep(8);}if(cancel)return r;
 auto fail=[&](const char *s){state->link.reset();if(!cancel)error=std::string(s)+" Built-in engine selected.";return r;};
 bool fresh=!state->link;
 if(fresh){state->link=std::make_unique<Uci>();state->skill={};state->elo={};state->limit.clear();state->threads.clear();state->hash.clear();state->level=-1;state->warmed=false;state->lastGame.clear();state->name="External UCI engine";state->author="Not reported";}
 auto& u=*state->link;u.cancel=&cancel;
 auto& name=state->name;auto& author=state->author;auto& skill=state->skill;auto& elo=state->elo;auto& limit=state->limit;auto& threads=state->threads;auto& hash=state->hash;
 if(fresh && !u.start(path))return fail("Could not launch the UCI engine.");
 if(fresh && (!u.send("uci") || !u.until("uciok",3600,[&](std::string line){
  if(line.rfind("id name ",0)==0)name=clean(line.substr(8));
  if(line.rfind("id author ",0)==0)author=clean(line.substr(10));
  if(line.rfind("option name ",0)!=0)return;
  auto split=line.find(" type ",12);if(split==std::string::npos)return;std::string n=line.substr(12,split-12),lower=n;
  for(char& c:lower)c=char(tolower((unsigned char)c));std::istringstream s(line.substr(split+6));std::string type,k;int lo=0,hi=-1;s>>type;
  if(type=="check" && lower=="uci_limitstrength")limit=n;
  if(type!="spin")return;
  while(s>>k){if(k=="min")s>>lo;else if(k=="max")s>>hi;}
  if(lo>hi || lo< -100000 || hi> 100000)return;
  if(lower=="skill level"||lower=="skill")skill={n,lo,hi,true};
  if(lower=="uci_elo")elo={n,lo,hi,true};
  if(lower=="threads" && lo<=1 && hi>=1)threads=n;
  if(lower=="hash" && lo<=16 && hi>=16)hash=n;
 })))return fail("No UCI handshake from the selected engine.");
 bool limited=!limit.empty() && elo.found;
 auto spin=[&](const Opt& o){return o.low+(o.high-o.low)*l/5;};
 auto option=[&](const std::string& n,const std::string& v){return u.send("setoption name "+n+" value "+v);};
 std::string str="No standard strength option reported";
 if(fresh && !threads.empty())option(threads,"1");if(fresh && !hash.empty())option(hash,"16");
 if(limited){if(state->level!=l){option(limit,"true");option(elo.name,std::to_string(spin(elo)));}str="UCI Elo "+std::to_string(spin(elo));}
 else if(skill.found){if(state->level!=l)option(skill.name,std::to_string(spin(skill)));str="Skill "+std::to_string(spin(skill));}
 {std::lock_guard<std::mutex> guard(info->lock);info->name=name;info->author=author;info->strength=str;}
 state->level=l;auto base=g.positions[0].fen();
 if((state->lastGame!=base || g.played.empty()) && !u.send("ucinewgame"))return fail("The UCI engine did not accept a new game.");
 state->lastGame=base;
 if(!u.send("isready") || !u.until("readyok",fresh?3000:950,[](std::string){}))return fail("The UCI engine did not become ready.");
 std::string cmd=base==start().fen()?"position startpos":"position fen "+base;
 if(!g.played.empty()){cmd+=" moves";for(auto m:g.played)cmd+=' '+uci(m);}
 // Oversized imported games exceed an anonymous pipe's safe line size. Fall back to the current FEN.
 if(cmd.size()>7000)cmd="position fen "+g.pos().fen();
 const int times[]={80,150,240,400,650,950};int budget=analysis?900:times[l];std::string best;
 const int side=g.pos().side;
 if(!u.send(cmd) || !u.send("go movetime "+std::to_string(budget)) || !u.until("bestmove",budget+(state->warmed?1250:4500),[&](std::string line){
  std::istringstream s(line);std::string token;s>>token;
  if(token=="bestmove"){s>>best;return;}if(token!="info")return;
  int cp=r.cp,d=r.depth;uint64_t n=r.nodes;bool mate=r.mate;std::string pv;
  while(s>>token){if(token=="string")break;else if(token=="depth")s>>d;else if(token=="nodes")s>>n;
   else if(token=="score"){std::string k;int v;if(s>>k>>v){mate=k=="mate";cp=k=="cp"?side*std::clamp(v,-30000,30000):mate?side*(v<0?-30000:30000):cp;}}
   else if(token=="pv"){auto p=g.pos();for(int i=0;i<6 && s>>token;i++){Move found;for(auto m:p.legal())if(uci(m)==token){found=m;break;}if(!found)break;if(!pv.empty())pv+=' ';pv+=san(p,found);p=p.next(found);}break;}
  }
  r.cp=cp;r.depth=d;r.nodes=n;r.mate=mate;if(!pv.empty())r.pv=pv;
 }))return fail("The UCI engine stopped responding.");
 for(auto m:g.pos().legal())if(uci(m)==best){r.move=m;break;}
 if(!r.move)return fail("The UCI engine returned no legal move.");
 state->warmed=true;u.cancel=nullptr;return r;
 };}
}
