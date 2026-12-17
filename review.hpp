#pragma once
#include "session.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
namespace chess {
struct Grade{std::string san,label,glyph;int cp=0;bool mate=false,book=false;double accuracy=0;};
class Review {
 std::atomic<bool> stopFlag{false};std::thread job;mutable std::mutex guard;
 std::vector<Grade> grades;std::string note;bool complete=false;
 static int material(const Pos& p,int side){const int v[]={0,100,320,335,510,955,0};int r=0;for(int n:p.board)if(n)r+=(n*side>0?1:-1)*v[abs(n)];return r;}
 static double win(int cp){return 100.0/(1+std::exp(-0.00375*std::clamp(cp,-1700,1700)));}
 static std::string coord(Move m){return square(m.from)+square(m.to)+(m.prom?std::string(1," pnbrqk"[m.prom]):"");}
 static std::vector<std::string> open(const Game& g){
  if(g.positions[0].fen()!=chess::start().fen())return {};
  return {"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6","e2e4 e7e5 g1f3 b8c6 f1c4 g8f6","e2e4 e7e5 g1f3 b8c6 f1c4 f8c5","e2e4 e7e5 g1f3 g8f6","e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4","e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4","e2e4 e7e6 d2d4 d7d5 b1c3","e2e4 c7c6 d2d4 d7d5 b1c3","e2e4 d7d5 e4d5 d8d5 b1c3","d2d4 d7d5 c2c4 e7e6 b1c3","d2d4 d7d5 c2c4 d5c4","d2d4 g8f6 c2c4 e7e6 b1c3 f8b4","d2d4 d7d5 g1f3 g8f6 c1f4","c2c4 e7e5 b1c3","g1f3 d7d5 d2d4"};
 }
 static Grade classify(const Game& g,size_t i,Result before,Result after,bool book){
  const auto& p=g.positions[i];const auto& q=g.positions[i+1];auto move=g.played[i];int side=p.side;
  int best=before.cp*side,actual=after.cp*side;bool exact=move==before.move;
  if(exact)actual=std::max(actual,best);
  double loss=std::max(0.0,win(best)-win(actual));int cpl=std::max(0,best-actual);
  double accuracy=std::clamp(103.1668*std::exp(-0.04354*loss)-3.1668,0.,100.);
  bool missesMate=before.mate && best>0 && !(after.mate && actual>0) && !exact;
  bool missedWin=(best>=260 && actual<=120 && loss>=18);
  bool sacrifice=false;
  int moved=abs(p.board[move.from]);
  if(moved>=N && moved<=Q && !move.prom && actual>=-40 && (exact || loss<=3)){
   for(auto a:q.legal())if(a.to==move.to){auto capture=q.next(a);int gave=material(p,side)-material(capture,side);
    if(gave>=170){auto answer=capture.legal();bool recover=false;for(auto m:answer)if(m.to==a.to && material(capture.next(m),side)>=material(p,side)-100){recover=true;break;}if(!recover){sacrifice=true;break;}}
   }
  }
  Grade r{g.notation[i],"","",after.cp,after.mate,book,accuracy};
  auto label=[&](const char* a,const char* b=""){r.label=a;r.glyph=b;};
  if(book)label("Book");
  else if(sacrifice && (actual>=30||exact))label("Brilliant","!!");
  else if((exact && ((before.mate && best>0)|| (best>=140 && material(p,side)<-220))) || (sacrifice && loss<=3))label("Great","!");
  else if(exact || cpl<=12)label("Best");
  else if(missesMate || missedWin)label("Miss","?");
  else if(loss<=2.5 || cpl<=30)label("Excellent","!");
  else if(loss<=6 || cpl<=65)label("Good","!?");
  else if(loss<=13)label("Inaccuracy","?!");
  else if(loss<=25)label("Mistake","?");
  else label("Blunder","??");
  return r;
 }
public:
 ~Review(){stop();}
 void stop(){stopFlag=true;if(job.joinable())job.join();}
 void clear(){stop();std::lock_guard<std::mutex> lock(guard);grades.clear();note.clear();complete=false;}
 void start(Game g,External ext,int level){
  clear();stopFlag=false;
  job=std::thread([this,g=std::move(g),ext=std::move(ext),level]() mutable{
   try{
   std::vector<uint64_t> keys; for(auto& p:g.positions)keys.push_back(p.hash());
   auto evaluate=[&](size_t i){
    auto& p=g.positions[i];if(!p.legal().n){Result r;r.mate=p.check();r.cp=r.mate?-p.side*30000:0;return r;}
    if(ext){Game prefix;prefix.positions.assign(g.positions.begin(),g.positions.begin()+i+1);prefix.played.assign(g.played.begin(),g.played.begin()+i);
     std::string error;auto r=ext(prefix,level,false,stopFlag,error);if(!error.empty() && !stopFlag){std::lock_guard<std::mutex> lock(guard);note=error;ext={};}else if(r.move || stopFlag)return r;
    }
    int first=std::max(0,int(i)-p.half);return search(p,std::vector<uint64_t>(keys.begin()+first,keys.begin()+i+1),5,false,stopFlag,95);
   };
   auto openings=open(g);std::string line;Result before=evaluate(0);
   for(size_t i=0;i<g.played.size() && !stopFlag;i++){
    if(i)line+=' ';if(!openings.empty())line+=coord(g.played[i]);
    openings.erase(std::remove_if(openings.begin(),openings.end(),[&](const auto& x){return x.compare(0,line.size(),line)!=0;}),openings.end());
    Result after=evaluate(i+1);if(stopFlag)break;auto grade=classify(g,i,before,after,!openings.empty());before=after;
    std::lock_guard<std::mutex> lock(guard);grades.push_back(std::move(grade));
   }
   }catch(...){std::lock_guard<std::mutex> lock(guard);note="Review ended early.";}
   std::lock_guard<std::mutex> lock(guard);complete=!stopFlag;
  });
 }
 struct Snapshot{std::vector<Grade> moves;std::string issue;bool complete;};
 Snapshot snapshot()const{std::lock_guard<std::mutex> lock(guard);return {grades,note,complete};}
 static std::string accuracy(const std::vector<Grade>& grades,const Game& g,int s){double sum=0;int n=0;for(size_t i=0;i<grades.size();i++)if(!grades[i].book && g.positions[i].side==s){sum+=grades[i].accuracy;n++;}return n?std::to_string(int(std::round(sum/n)))+"%":"n/a";}
};
}
