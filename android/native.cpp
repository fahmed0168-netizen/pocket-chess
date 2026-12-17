#include <jni.h>
#include "../review.hpp"
#include "../appearance.hpp"
#include <cstring>
#include <cstdio>
using namespace chess;
static Session game;static Review review;static Game reviewed;static int cursor=-1;static bool isReview=false;static Moves pending;static bool intended=false;
static std::string get(JNIEnv* e,jstring s){if(!s)return {};auto b=e->GetStringUTFChars(s,nullptr);if(!b)return {};std::string t(b);e->ReleaseStringUTFChars(s,b);return t;}
static const Game& shown(){return isReview?reviewed:game.game;}
static const Pos& pos(){return cursor<0?game.game.pos():shown().positions[std::min(cursor,int(shown().played.size()))];}
static bool move(Move m){if(intended){if(game.claimMove(m))intended=false;else game.note="That move would not allow a draw claim.";return false;}return game.play(m);}
extern "C" JNIEXPORT jint JNICALL Java_com_pocketchess_MainActivity_tick(JNIEnv*,jclass){return (game.tick()?1:0) | ((game.busy()||cursor>=0||game.enabledClock())?2:0);}
extern "C" JNIEXPORT jintArray JNICALL Java_com_pocketchess_MainActivity_state(JNIEnv* e,jclass){
 const auto& p=pos();jint a[96]{};for(int i=0;i<64;i++)a[i]=p.board[i];
 int idx=cursor<0?int(game.game.played.size()):cursor;Move last=idx?shown().played[idx-1]:Move{};
 a[64]=game.flip;a[65]=game.theme;a[66]=game.set;a[67]=game.dots;a[68]=cursor<0?game.selected:-1;a[69]=last.from;a[70]=last.to;a[71]=p.check()?p.king[p.side<0]:-1;a[72]=cursor<0?game.hint.from:-1;a[73]=cursor<0?game.hint.to:-1;
 uint64_t mask=0;if(cursor<0)for(auto m:game.options)mask|=1ULL<<m.to;a[74]=(jint)mask;a[75]=(jint)(mask>>32);
 a[76]=game.report.cp;if(cursor>=0){auto s=isReview?review.snapshot():Review::Snapshot{};a[76]=(cursor>0 && cursor<=int(s.moves.size()))?s.moves[cursor-1].cp:0;a[92]=s.moves.size();a[94]=s.complete;}
 a[77]=game.getTime(1);a[78]=game.getTime(-1);a[79]=game.enabledClock() && cursor<0;a[80]=game.sound;a[81]=game.mode;a[82]=game.level;a[83]=game.clock;a[84]=cursor;a[85]=int(shown().played.size());a[86]=game.busy();a[87]=game.canClaim()||intended;a[88]=p.side;a[89]=!game.end.empty()||game.aiTurn();a[90]=intended;a[91]=isReview;a[93]=shown().positions.front().side;a[95]=shown().positions.front().full;
 auto out=e->NewIntArray(96);e->SetIntArrayRegion(out,0,96,a);return out;
}
extern "C" JNIEXPORT jint JNICALL Java_com_pocketchess_MainActivity_select(JNIEnv*,jclass,jint square){if(cursor>=0 || square<0 || square>63)return 0;pending=game.choose(square);if(pending.n>1)return 2;if(pending.n==1)return move(pending.v[0])?1:0;return 0;}
extern "C" JNIEXPORT void JNICALL Java_com_pocketchess_MainActivity_beginDrag(JNIEnv*,jclass,jint square){if(cursor<0 && square>=0 && square<64 && game.selected!=square)game.choose(square);}
extern "C" JNIEXPORT jint JNICALL Java_com_pocketchess_MainActivity_drop(JNIEnv*,jclass,jint square){if(cursor>=0 || square<0 || square>63)return 0;pending.n=0;for(auto m:game.options)if(m.to==square)pending.add(m.from,m.to,m.prom);if(pending.n>1)return 2;return pending.n==1 && move(pending.v[0])?1:0;}
extern "C" JNIEXPORT jint JNICALL Java_com_pocketchess_MainActivity_promote(JNIEnv*,jclass,jint index){if(index<0 || index>=pending.n)return 0;auto p=pending.v[index];pending.n=0;return move(p)?1:0;}
extern "C" JNIEXPORT void JNICALL Java_com_pocketchess_MainActivity_action(JNIEnv*,jclass,jint a,jint v){
 switch(a){case 0: review.stop();cursor=-1;isReview=false;intended=false;game.reset(v);break;
 case 1:game.undo();intended=false;break;case 2:game.analyze();break;case 3:game.flip=!game.flip;break;
 case 4:game.theme=std::clamp(v,0,int(boards.size())-1);break;case 5:game.set=std::clamp(v,0,int(pieces.size())-1);break;case 6:game.level=v;game.changedSearch();break;case 7:game.clock=v;game.clockReset();game.note="Clock restarted.";break;
 case 8:game.sound=v!=0;break;case 9:game.dots=v!=0;break;
 case 10:if(!game.game.played.empty()){reviewed=game.game;cursor=0;isReview=true;review.start(reviewed,{},game.level);}break;
 case 11:if(cursor>=0)cursor=std::clamp(cursor+v,0,int(shown().played.size()));break;
 case 12:review.stop();isReview=false;cursor=-1;break;
 case 13:if(intended){intended=false;game.note.clear();}else if(!game.claim() && game.canClaim()){intended=true;game.note="Select the intended move to claim the draw.";}break;
 case 14:if(v>0 && v<=int(shown().played.size()))cursor=v;break;
 }
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_pocketchess_MainActivity_load(JNIEnv* e,jclass,jstring js,jboolean fen){auto s=get(e,js);Game g;bool ok=fen?Pos::parse(s,g.positions.front()):Game::loadPGN(s,g);if(ok){review.stop();cursor=-1;isReview=false;intended=false;game.install(std::move(g));}return ok;}
extern "C" JNIEXPORT jstring JNICALL Java_com_pocketchess_MainActivity_reportText(JNIEnv* e,jclass,jint t){
 std::string s;
 switch(t){
 case 0:s=game.game.pos().fen();break;case 1:s=game.game.pgn(game.gameResult());break;
 case 2:if(cursor<0)s=game.status();else s="Move "+std::to_string(cursor)+" of "+std::to_string(shown().played.size());break;
 case 3:if(cursor<0){
   if(game.busy())s="Engine thinking...";else if(game.report.move){char buf[100];if(game.report.mate)s=game.report.cp>0?"White has mate":"Black has mate";else{std::snprintf(buf,sizeof(buf),"%+.2f  /  depth %d",game.report.cp/100.,game.report.depth);s=buf;}}
   else s="No evaluation yet";
   if(!game.note.empty())s+="\n"+game.note;else if(!game.report.pv.empty())s+="\n"+game.report.pv;
  }else if(isReview){auto r=review.snapshot();s="White "+Review::accuracy(r.moves,reviewed,1)+"  /  Black "+Review::accuracy(r.moves,reviewed,-1)+"\n";
   s+=r.complete?"Review finished":"Reviewing "+std::to_string(r.moves.size())+" / "+std::to_string(reviewed.played.size());
   s+="\nEngine estimates, not Chess.com's formula.";if(!r.issue.empty())s+="\n"+r.issue;
   if(cursor && cursor<=int(r.moves.size())){auto g=r.moves[cursor-1];s+="\n"+g.san+g.glyph+"  /  "+g.label+"  /  "+(g.mate?(g.cp>0?"White has mate":"Black has mate"):std::to_string(g.cp)+" cp");}
  }else s="Select a move to replay it, or tap Live to return.";break;
 case 4:{const auto& g=shown();int n=g.played.size();auto r=cursor<0?Review::Snapshot{}:review.snapshot();int center=cursor<0?n:cursor;int begin=cursor<0?std::max(0,n-8):std::max(0,std::min(center-4,n-8));
  for(int i=begin;i<std::min(n,begin+8);i++){
   if(!s.empty())s+='\n';const auto& p=g.positions[i];s+=(i+1==cursor?">  ":"    ")+std::to_string(p.full)+(p.side>0?".  ":"...  ")+g.notation[i];if(i<int(r.moves.size()))s+=r.moves[i].glyph+"    "+r.moves[i].label;
  }if(s.empty())s="Your moves will appear here.";break;}
 }
 return e->NewStringUTF(s.c_str());
}

extern "C" JNIEXPORT jobjectArray JNICALL Java_com_pocketchess_MainActivity_moveData(JNIEnv* e,jclass){
 const auto& g=shown();auto r=isReview?review.snapshot():Review::Snapshot{};jclass string=e->FindClass("java/lang/String");int n=g.notation.size();auto out=e->NewObjectArray(2*n,string,nullptr);
 for(int i=0;i<n;i++){
  std::string s=g.notation[i],label;if(i<int(r.moves.size())){s+=r.moves[i].glyph;label=r.moves[i].label;}
  auto a=e->NewStringUTF(s.c_str()),b=e->NewStringUTF(label.c_str());e->SetObjectArrayElement(out,i*2,a);e->SetObjectArrayElement(out,i*2+1,b);e->DeleteLocalRef(a);e->DeleteLocalRef(b);
 }return out;
}
