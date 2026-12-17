#pragma once
#include <array>
#include <string>
#include <vector>
#include <cstdint>
#include <atomic>
namespace chess {
enum {P=1,N,B,R,Q,K};
struct Move {int from=-1,to=-1,prom=0; bool operator==(Move m) const{return from==m.from && to==m.to && prom==m.prom;} explicit operator bool() const{return from>=0;}};
struct Moves {std::array<Move,256> v; int n=0; void add(int f,int t,int p=0){v[n++]={f,t,p};} Move* begin(){return v.data();} Move* end(){return v.data()+n;} const Move* begin() const{return v.data();} const Move* end() const{return v.data()+n;}};
struct Pos {
 std::array<int8_t,64> board{}; int side=1,castle=15,ep=-1,half=0,full=1; std::array<int,2> king{4,60};
 bool attacked(int s,int by) const; bool check() const{return attacked(king[side<0],-side);}
 Pos next(Move m) const; Moves legal(bool tactical=false) const; bool dead() const;
 uint64_t hash(bool rule=false) const; int effectiveEP() const;
 std::string fen() const; static bool parse(const std::string&,Pos&);
};
Pos start(); std::string square(int); std::string san(const Pos&,Move); uint64_t perft(const Pos&,int);
struct Game {
 std::vector<Pos> positions{start()}; std::vector<Move> played; std::vector<std::string> notation;
 const Pos& pos() const{return positions.back();} void play(Move); void undo(); int repeats() const;
 std::string outcome() const; bool claimable() const{return pos().half>=100 || repeats()>=3;}
 bool claimWith(Move) const; std::string pgn(std::string result="") const; static bool loadPGN(const std::string&,Game&);
 std::string importedResult="*";
};
struct Result {Move move; int cp=0,depth=0; uint64_t nodes=0; bool mate=false; std::string pv;};
Result search(Pos,std::vector<uint64_t>,int level,bool analysis,const std::atomic<bool>& cancel,int maxMs=0);
}
