#include "chess.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
namespace chess {
using Clock=std::chrono::steady_clock;
static constexpr int value[]={0,100,320,335,510,955,20000};
static constexpr int MATE=30000;
static int evaluate(const Pos& p){
 int material=0, score=0, bishops[2]={};
 for(int i=0;i<64;i++)if(abs(p.board[i])>=N && abs(p.board[i])<=Q)material+=value[abs(p.board[i])];
 for(int i=0;i<64;i++){
  int pc=p.board[i];if(!pc)continue;int sign=pc<0?-1:1,t=abs(pc),x=i&7,y=sign>0?i/8:7-i/8;
  int center=14-abs(2*x-7)-abs(2*y-7),a=0;
  switch(t){
   case P:a=y*7+center*2;break;case N:a=center*5-18;break;case B:a=center*3;bishops[sign<0]++;break;
   case R:a=(y==6?16:0)+center;break;case Q:a=center-((material>5200 && y>1)?10:0);break;
   case K:a=material<2400?center*5:((y==0&&(x==6||x==2))?32:-center*3-y*9);break;
  }
  score+=sign*(value[t]+a);
 }
 return (score+(bishops[0]>=2?24:0)-(bishops[1]>=2?24:0))*p.side+8;
}
struct Entry{uint64_t key=0;Move move;int16_t score=0;int8_t depth=0,bound=0;};
struct Search {
 std::vector<Entry> tt=std::vector<Entry>(16384);
 std::vector<uint64_t> history; const std::atomic<bool>& cancel; Clock::time_point end; uint64_t nodes=0; bool stop=false;
 Search(std::vector<uint64_t> h,const std::atomic<bool>& c,int ms):history(std::move(h)),cancel(c),end(Clock::now()+std::chrono::milliseconds(ms)){}
 bool expired(){return cancel.load(std::memory_order_relaxed)||Clock::now()>=end;}
 bool tick(){++nodes;if((nodes&127)==0 && expired())stop=true;return stop;}
 int seen(uint64_t key,int half) const{int count=0;size_t n=history.size();for(int i=0;i<=half && size_t(i)<n;i++)count+=history[n-1-i]==key;return count;}
 static int order(const Pos& p,Move m,Move hash){if(m==hash)return 999999;int cap=abs(p.board[m.to]);if(!cap && abs(p.board[m.from])==P && m.to==p.ep)cap=P;return (cap?10000+10*value[cap]-value[abs(p.board[m.from])]:0)+(m.prom?20000+value[m.prom]:0);}
 void sort(const Pos& p,Moves& moves,Move first){std::sort(moves.begin(),moves.end(),[&](Move a,Move b){return order(p,a,first)>order(p,b,first);});}
 int q(const Pos& p,int a,int b,int ply,int qd){
  if(tick())return 0;
  bool check=p.check();if(p.half>=100 || p.dead() || seen(p.hash(),p.half)>=3){if(!p.legal().n && check)return -MATE+ply;return 0;}
  auto ms=p.legal(!check);
  if(!ms.n && (check || !p.legal().n))return check?-MATE+ply:0;
  int stand=evaluate(p);if(qd>=8)return stand;
  if(!check){if(stand>=b)return stand;a=std::max(a,stand);}
  sort(p,ms,{});for(auto m:ms){auto next=p.next(m);history.push_back(next.hash());int v=-q(next,-b,-a,ply+1,qd+1);history.pop_back();if(stop)return 0;if(v>=b)return v;a=std::max(a,v);}return a;
 }
 int ab(const Pos& p,int depth,int a,int b,int ply){
  if(depth<=0)return q(p,a,b,ply,0);if(tick())return 0;
  auto ms=p.legal();if(!ms.n)return p.check()?-MATE+ply:0;
  auto key=p.hash();int repeated=seen(key,p.half);if(p.half>=100 || p.dead() || repeated>=3)return 0;
  key=p.hash(true);auto& slot=tt[key&(tt.size()-1)];Entry cached=slot;Move first;
  if(cached.key==key){first=cached.move;if(repeated<=1 && cached.depth>=depth && abs(cached.score)<MATE-100 && (cached.bound==0 || (cached.bound==1 && cached.score>=b) || (cached.bound==-1 && cached.score<=a)))return cached.score;}
  sort(p,ms,first);int best=-MATE,old=a;Move candidate;
  for(auto m:ms){auto next=p.next(m);history.push_back(next.hash());int v=-ab(next,depth-1,-b,-a,ply+1);history.pop_back();if(stop)return 0;
   if(v>best){best=v;candidate=m;}a=std::max(a,v);if(a>=b)break;}
  if(repeated<=1)slot={key,candidate,(int16_t)best,(int8_t)depth,(int8_t)(best>=b?1:best<=old?-1:0)};
  return best;
 }
};
Result search(Pos p,std::vector<uint64_t> hist,int level,bool analysis,const std::atomic<bool>& cancel,int maxMs){
 const int caps[]={1,2,3,4,6,9}, times[]={55,90,155,260,480,820};
 level=std::max(0,std::min(5,level));int cap=analysis?9:caps[level];int ms=maxMs>0?maxMs:(analysis?850:times[level]);
 if(hist.empty() || hist.back()!=p.hash())hist.push_back(p.hash());
 Search s(std::move(hist),cancel,ms);auto all=p.legal();Result r;
 if(!all.n){r.mate=p.check();r.cp=r.mate?-MATE*p.side:0;return r;}
 if(p.dead() || p.half>=150 || s.seen(p.hash(),p.half)>=5)return r;
 s.sort(p,all,{});r.move=*all.begin();r.cp=evaluate(p)*p.side;
 for(int d=1;d<=cap;d++){
  s.sort(p,all,r.move);int best=-MATE-1;Move chosen;
  for(auto m:all){if(s.expired()){s.stop=true;break;}
   auto x=p.next(m);s.history.push_back(x.hash());int v=-s.ab(x,d-1,-MATE,best>=-MATE?-best:MATE,1);s.history.pop_back();if(s.stop)break;
   if(v>best){best=v;chosen=m;}
  }
  if(s.stop)break;r.move=chosen;r.cp=best*p.side;r.depth=d;r.mate=abs(best)>MATE-100;
  auto pv=p;Move move=r.move;r.pv.clear();for(int k=0;k<d && move;k++){if(k)r.pv+=' ';r.pv+=san(pv,move);pv=pv.next(move);auto k2=pv.hash(true);auto& e=s.tt[k2&(s.tt.size()-1)];if(e.key!=k2)break;move={};for(auto x:pv.legal())if(x==e.move){move=x;break;}}
  if(r.mate)break;
 }
 r.nodes=s.nodes;return r;
}
}
