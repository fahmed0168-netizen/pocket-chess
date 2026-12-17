#pragma once
#include "chess.hpp"
#include <functional>
#include <thread>
#include <mutex>
#include <chrono>
#include <cmath>
namespace chess {
using Mono=std::chrono::steady_clock;
using External=std::function<Result(const Game&,int,bool,const std::atomic<bool>&,std::string&)>;
class Session {
 std::atomic<bool> cancel{false},ready{false};std::thread job;Result pending;std::string issue;int purpose=0;
 struct ClockPair{long long w=0,b=0;};std::vector<ClockPair> times; ClockPair left;
 Mono::time_point stamp=Mono::now();bool started=false,useExternal=false;
 void launch(int p){
  stop();purpose=p;Game g=game;int l=level;External ext=useExternal?external:External{};cancel=false;ready=false;
  job=std::thread([this,g=std::move(g),l,p,ext]{
   std::string error;Result result;try{
    if(ext)result=ext(g,l,p!=1,cancel,error);
    if(!cancel && (!ext || !error.empty() || !result.move)){
     std::vector<uint64_t> hist;size_t n=g.positions.size();size_t first=n>size_t(g.pos().half+1)?n-g.pos().half-1:0;
     for(size_t i=first;i<n;i++)hist.push_back(g.positions[i].hash());
     result=search(g.pos(),std::move(hist),l,p!=1,cancel);
    }
   } catch(...) {error="Engine error. Built-in selected.";}
   pending=std::move(result);issue=std::move(error);ready.store(true,std::memory_order_release);
  });
 }
 void stop(){cancel=true;if(job.joinable())job.join();ready=false;purpose=0;}
 static int matingPiece(const Pos& p,int s){int n=0,b=0,mask=0,other=0,otherMask=0,otherNonB=0;
  for(int i=0;i<64;i++){int v=p.board[i]*s;if(v==P||v==R||v==Q)return 1;if(v==N)n++;if(v==B){b++;mask|=1<<((i%8+i/8)&1);}if(v<0 && v!=-K){other++;if(v==-B)otherMask|=1<<((i%8+i/8)&1);else otherNonB++;}}
  if(n>1 || (n && b) || mask==3)return 1;if(n && other)return 1;
  return b && (otherNonB || ((mask|otherMask)==3));
 }
public:
 Game game;int mode=0,level=2,clock=0,theme=0,set=0;bool flip=false,sound=true,dots=true,autoAnalyze=true;
 int selected=-1;Moves options{};Move hint{};Result report{};std::string end,note;External external;
 ~Session(){stop();}
 bool aiTurn() const{return mode==0?game.pos().side<0:mode==1?game.pos().side>0:false;}
 bool analysisMode() const{return mode==3;}
 bool enabledClock() const{return clock>0 && !analysisMode();}
 bool busy() const{return purpose!=0;}
 bool usingExternal() const{return useExternal;}
 void setExternal(bool on){stop();useExternal=on;report={};hint={};note.clear();}
 void changedSearch(){stop();report={};hint={};}
 int getTime(int color)const{return int((std::max(0LL,color>0?left.w:left.b)+999)/1000);}
 void updateClock(){auto now=Mono::now();if(started && end.empty() && enabledClock()){
  auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-stamp).count();auto& t=game.pos().side>0?left.w:left.b;
  if(elapsed>0){t=std::max(0LL,t-elapsed);stamp+=std::chrono::milliseconds(elapsed);}
  if(!t){end=matingPiece(game.pos(),-game.pos().side)?(game.pos().side>0?"Black wins on time":"White wins on time"):"Draw on time (no possible mate)";stop();}
 }else stamp=now;}
 void clockReset(){const int mins[]={0,1,3,5,10,15};left={mins[clock]*60000LL,mins[clock]*60000LL};times.clear();started=aiTurn();stamp=Mono::now();}
 void clear(){selected=-1;options.n=0;hint={};}
 void reset(int m){stop();mode=m;game=Game{};end.clear();note.clear();report={};clear();flip=m==1;clockReset();}
 void install(Game g){stop();mode=3;game=std::move(g);report={};clear();note.clear();end=game.outcome();clockReset();}
 std::string gameResult() const{return end.empty()?game.importedResult:end[0]=='D'?"1/2-1/2":end[0]=='W'?"1-0":"0-1";}
 void undo(){
  if(game.played.empty())return;updateClock();stop();
  auto one=[&]{game.undo();if(!times.empty()){left=times.back();times.pop_back();}};one();if(mode<2 && aiTurn() && !game.played.empty())one();
  end=game.outcome();note.clear();report={};clear();stamp=Mono::now();started=!game.played.empty() || aiTurn();
 }
 bool canClaim() const {if(!end.empty() || aiTurn() || analysisMode())return false;if(game.claimable())return true;
  if(game.pos().half<99 && game.positions.size()<8)return false;for(auto m:game.pos().legal())if(game.claimWith(m))return true;return false;}
 bool claim(){
  if(!canClaim())return false;
  if(game.claimable()){end=game.pos().half>=100?"Draw claimed by the 50-move rule":"Draw claimed by threefold repetition";stop();clear();return true;}
  note="Select a move and use Claim to make an intended-move claim.";
  return false;
 }
 bool claimMove(Move m){if(!end.empty() || aiTurn() || analysisMode() || !game.claimWith(m))return false;auto next=game.pos().next(m);end=next.half>=100?"Draw claimed by the 50-move rule":"Draw claimed by threefold repetition";stop();clear();return true;}
 bool play(Move m){
  updateClock();if(!end.empty())return false;auto legal=game.pos().legal();bool found=false;for(auto x:legal)found|=x==m;if(!found)return false;
  stop();times.push_back(left);if(enabledClock() && clock==5){auto& t=game.pos().side>0?left.w:left.b;t+=10000;}
  game.play(m);started=true;stamp=Mono::now();report={};clear();end=game.outcome();return true;
 }
 Moves choose(int sq){
  Moves matches;if(sq<0 || !end.empty() || aiTurn())return matches;
  for(auto m:options)if(m.to==sq)matches.add(m.from,m.to,m.prom);
  if(matches.n)return matches;
  if(game.pos().board[sq]*game.pos().side>0 && selected!=sq){selected=sq;options.n=0;
   for(auto m:game.pos().legal())if(m.from==sq)options.add(m.from,m.to,m.prom);
  } else {selected=-1;options.n=0;}
  return matches;
 }
 void analyze(){if(!aiTurn() && end.empty())launch(2);}
 bool tick(){
  updateClock();bool moved=false;
  if(ready.load(std::memory_order_acquire)){
   if(job.joinable())job.join();ready=false;int p=purpose;purpose=0;
   auto r=pending;if(!issue.empty()){useExternal=false;note=issue;}
   if(p==1 && end.empty() && aiTurn()){
    if(game.claimable() && r.cp*game.pos().side<=0){end=game.pos().half>=100?"Draw claimed by the engine (50 moves)":"Draw claimed by the engine (repetition)";clear();}
    else if(r.move)moved=play(r.move);
   }
   if(p==2)hint=r.move;report=r;
  }
  if(!busy() && end.empty()){
   if(aiTurn())launch(1);
   else if(analysisMode() && autoAnalyze && !report.move)launch(3);
  }
  return moved;
 }
 std::string status() const{if(!end.empty())return end;return std::string(game.pos().side>0?"White":"Black")+(game.pos().check()?" is in check":aiTurn()?" engine to move":" to move");}
};
}
