#include "../review.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <set>
#include <sstream>
#include <cstdlib>
using namespace chess;
void require(bool x,const std::string& why){if(!x){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
Pos fen(std::string s){Pos p;require(Pos::parse(s,p),"parse: "+s);return p;}
Move bySAN(const Pos& p,const std::string& want){for(auto m:p.legal())if(san(p,m)==want)return m;return {};}
void play(Game& g,const std::string& s){auto m=bySAN(g.pos(),s);require(bool(m),"SAN "+s+" in "+g.pos().fen());g.play(m);}
std::string coord(Move m){return square(m.from)+square(m.to)+(m.prom?std::string(1," pnbrqk"[m.prom]):"");}
int main(int argc,char** argv){
 if(argc>1 && std::string(argv[1])=="--oracle"){
  std::string l;while(std::getline(std::cin,l)){Pos p;if(!Pos::parse(l,p)){std::cout<<"INVALID\n";continue;}auto ms=p.legal();std::vector<std::string> out;
   for(auto m:ms)out.push_back(coord(m)+":"+san(p,m));std::sort(out.begin(),out.end());for(auto& x:out)std::cout<<x<<' ';std::cout<<'\n';}return 0;
 }
 const auto a=start();
 const auto b=fen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1");
 const auto c=fen("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1");
 const auto d=fen("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1");
 const auto e=fen("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
 std::vector<std::pair<Pos,std::vector<uint64_t>>> cases={{a,{20,400,8902,197281,4865609}},{b,{48,2039,97862,4085603}},{c,{14,191,2812,43238,674624}},{d,{6,264,9467,422333}},{e,{44,1486,62379,2103487}}};
 for(auto& c:cases){int depth=1;for(auto count:c.second){auto actual=perft(c.first,depth);require(actual==count,"perft depth "+std::to_string(depth)+" expected "+std::to_string(count)+" got "+std::to_string(actual));depth++;}}
 std::cout<<"Perft: 22 reference counts passed (start, Kiwipete and three special-rule positions)\n";
 Game g;for(auto s:{"f3","e5","g4","Qh4#"})play(g,s);require(g.outcome()=="Black wins by checkmate","Fool's Mate");auto pg=g.pgn();
 Game p;require(Game::loadPGN(pg,p) && p.pos().fen()==g.pos().fen() && p.pgn()==pg,"PGN round trip");
 require(Game::loadPGN("[Result \"0-1\"]\n1.f3 {test} e5 (1...d5 (1...Nf6)) 2.g4 $3 Qh4# 0-1",p),"PGN comments and variants");
 require(!Game::loadPGN("1. e5 *",p),"illegal move PGN");
 require(!Game::loadPGN("1. e4 e5 1-0 1. d4 *",p),"reject multiple games");
 Game rep;for(int i=0;i<4;i++){play(rep,"Nf3");play(rep,"Nf6");play(rep,"Ng1");if(i==1){auto m=bySAN(rep.pos(),"Ng8");require(rep.claimWith(m),"claim by intended move");}play(rep,"Ng8");if(i==1)require(rep.claimable() && rep.repeats()==3 && rep.outcome().empty(),"threefold claim is not automatic");}
 require(rep.outcome()=="Draw by fivefold repetition","automatic fivefold");
 auto ep=fen("k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");require(ep.effectiveEP()==-1 && !bySAN(ep,"exd6"),"pinned en passant");
 auto ep2=fen("k7/8/8/3pP3/8/8/8/4K3 w - d6 0 1");auto em=bySAN(ep2,"exd6");require(bool(em) && ep2.next(em).board[35]==0 && ep2.next(em).board[43]==P,"en passant capture");
 auto pro=fen("4k3/P7/8/8/8/8/8/4K3 w - - 0 1");for(auto s:{"a8=Q+","a8=R+","a8=B","a8=N"})require(bool(bySAN(pro,s)),"promotion");
 auto castle=fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");for(auto s:{"O-O","O-O-O"})require(bool(bySAN(castle,s)),"castling");
 require(!bySAN(fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1"),"O-O"),"cannot castle through check");
 Game drawn;drawn.positions={fen("7k/5K2/6Q1/8/8/8/8/8 b - - 0 1")};require(drawn.outcome()=="Draw by stalemate","stalemate");
 drawn.positions={fen("7k/8/8/8/8/8/8/K1B5 w - - 0 1")};require(drawn.outcome()=="Draw by insufficient material","dead position");
 drawn.positions={fen("7k/8/8/8/8/8/8/KR6 w - - 100 60")};require(drawn.claimable() && drawn.outcome().empty(),"50 moves claim");
 drawn.positions={fen("7k/8/8/8/8/8/8/KR6 w - - 150 100")};require(drawn.outcome()=="Draw by the 75-move rule","75 moves automatic");
 std::atomic<bool> cancel{false};Game ai;
 for(int i=0;i<240 && ai.outcome().empty();i++){std::vector<uint64_t> h;for(auto q:ai.positions)h.push_back(q.hash());auto r=search(ai.pos(),h,0,false,cancel,20);auto moves=ai.pos().legal();require(r.move && std::find(moves.begin(),moves.end(),r.move)!=moves.end(),"engine returns legal move");ai.play(r.move);}
 require(!ai.outcome().empty(),"scripted engine game reaches terminal outcome");require(Game::loadPGN(ai.pgn(),p)&&p.pos().fen()==ai.pos().fen(),"engine game PGN replay");
 Review r;r.start(g,{},2);for(int i=0;i<80 && !r.snapshot().complete;i++)std::this_thread::sleep_for(std::chrono::milliseconds(25));auto report=r.snapshot();require(report.complete && report.moves.size()==4 && report.moves[3].mate,"game review");
 std::cout<<"Rules, PGN round trip, full engine game ("<<ai.played.size()<<" plies; "<<ai.outcome()<<"), and engine-based review passed.\n";
}
