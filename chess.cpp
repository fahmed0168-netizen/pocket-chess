#include "chess.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <unordered_map>
namespace chess {
static const char* letters=" PNBRQK";
static const int knight[8][2]={{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
static const int ray[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
static bool inside(int x,int y){return unsigned(x)<8 && unsigned(y)<8;}
std::string square(int s){if(s<0)return "-"; return {char('a'+(s&7)),char('1'+(s>>3))};}
static int fromSquare(const std::string& s){return s.size()==2 && inside(s[0]-'a',s[1]-'1') ? s[0]-'a'+8*(s[1]-'1'):-1;}
bool Pos::attacked(int s,int by) const{
 int x=s&7,y=s>>3;
 for(int i:{-1,1})if(inside(x+i,y-by) && board[(y-by)*8+x+i]==by*P)return true;
 for(auto& d:knight)if(inside(x+d[0],y+d[1]) && board[(y+d[1])*8+x+d[0]]==by*N)return true;
 for(int i=0;i<8;i++)for(int t=1;;t++){
  int a=x+t*ray[i][0],b=y+t*ray[i][1]; if(!inside(a,b))break;
  int p=board[b*8+a]*by; if(!p)continue;
  if(p==Q || p==(i<4?R:B) || (t==1 && p==K))return true;
  break;
 }
 return false;
}
Pos Pos::next(Move m) const{
 Pos b=*this; int piece=board[m.from],captured=board[m.to],t=abs(piece); b.ep=-1; b.side=-side;
 b.board[m.from]=0; b.board[m.to]=m.prom?side*m.prom:piece;
 if(t==P){if(m.to==ep && !captured){b.board[m.to-side*8]=0;captured=-side;} if(abs(m.to-m.from)==16)b.ep=(m.from+m.to)/2;}
 if(t==K){b.king[side<0]=m.to; b.castle&=side>0?12:3;
  if(m.to==m.from+2){b.board[m.from+1]=b.board[m.from+3]; b.board[m.from+3]=0;}
  if(m.to==m.from-2){b.board[m.from-1]=b.board[m.from-4]; b.board[m.from-4]=0;}
 }
 for(int i=0;i<4;i++){int corner=std::array<int,4>{7,0,63,56}[i]; if(m.from==corner || m.to==corner)b.castle&=~(1<<i);}
 b.half=(t==P || captured)?0:std::min(99999,half+1); b.full=std::min(999999,full+(side<0)); return b;
}
Moves Pos::legal(bool tactical) const{
 Moves out;
 auto put=[&](int f,int t,int p=0){if(abs(board[t])==K)return; Move m{f,t,p}; auto b=next(m); if(!b.attacked(b.king[side<0],-side))out.add(f,t,p);};
 for(int f=0;f<64;f++){
  int p=board[f]*side,x=f&7,y=f>>3;
  if(p<=0)continue;
  if(p==P){
   int b=y+side; if(!inside(x,b))continue;
   bool prom=b==7 || b==0;
   auto push=[&](int t){if(prom)for(int q:{Q,R,B,N})put(f,t,q);else put(f,t);};
   int t=b*8+x;
   if(!board[t] && (!tactical || prom)){
    push(t); int two=t+8*side;
    if(y==(side>0?1:6) && !board[two])put(f,two);
   }
   for(int a:{x-1,x+1})if(inside(a,b)){
    t=b*8+a; if(board[t]*side<0 || t==ep)push(t);
   }
  }else if(p==N){
   for(auto& d:knight){int a=x+d[0],b=y+d[1],t=b*8+a;if(inside(a,b) && board[t]*side<=0 && (!tactical || board[t]))put(f,t);}
  }else{
   int low=p==B?4:0,high=p==R?4:8;
   for(int i=low;i<high;i++)for(int n=1;;n++){
    int a=x+n*ray[i][0],b=y+n*ray[i][1],t=b*8+a;if(!inside(a,b) || board[t]*side>0)break;
    if(!tactical || board[t])put(f,t);
    if(board[t] || p==K)break;
   }
   if(!tactical && p==K && (x==4 && y==(side>0?0:7)) && !attacked(f,-side)){
    int c=castle>>(side<0?2:0);
    if((c&1) && board[f+3]==side*R && !board[f+1] && !board[f+2] && !attacked(f+1,-side))put(f,f+2);
    if((c&2) && board[f-4]==side*R && !board[f-1] && !board[f-2] && !board[f-3] && !attacked(f-1,-side))put(f,f-2);
   }
  }
 }
 return out;
}
bool Pos::dead() const{
 int knights=0,bishops=0,col=-1; bool mixed=false;
 for(int i=0;i<64;i++)switch(abs(board[i])){
 case P:case R:case Q:return false;case N:knights++;break;
 case B:{int c=((i/8)+(i%8))%2;if(col>=0 && col!=c)mixed=true;col=c;bishops++;break;}
 }
 return (bishops==0 && knights<=1) || (knights==0 && !mixed);
}
int Pos::effectiveEP() const{
 if(ep<0)return -1;
 for(int dx:{-1,1}){
  int x=(ep&7)+dx;if(unsigned(x)>=8)continue;int from=ep-side*8+dx;
  if(board[from]==side*P){auto b=next({from,ep,0});if(!b.attacked(b.king[side<0],-side))return ep;}
 }
 return -1;
}
static uint64_t mix(uint64_t x){x+=(uint64_t)0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
uint64_t Pos::hash(bool rule) const{
 static const auto key=[](){ std::array<std::array<uint64_t,13>,64> a{};for(int i=0;i<64;i++)for(int j=0;j<13;j++)a[i][j]=j==6?0:mix(i*13+j);return a;}();
 uint64_t h=mix(900+castle)^mix(930+effectiveEP())^(side<0?mix(1010):0ULL);for(int i=0;i<64;i++)h^=key[i][board[i]+6];return rule?h^mix(2000+half):h;
}
std::string Pos::fen() const{
 std::string s;for(int y=7;y>=0;y--){int n=0;for(int x=0;x<8;x++){int p=board[y*8+x];if(!p){n++;continue;}if(n){s+=char('0'+n);n=0;}s+=p>0?letters[p]:char(tolower(letters[-p]));}if(n)s+=char('0'+n);if(y)s+='/';}
 s+=side>0?" w ":" b ";if(!castle)s+='-';else for(int i=0;i<4;i++)if(castle&(1<<i))s+="KQkq"[i];
 return s+" "+square(ep)+" "+std::to_string(half)+" "+std::to_string(full);
}
bool Pos::parse(const std::string& s,Pos& out){
 std::istringstream in(s);std::string a,b,c,d,e,f,extra; if(!(in>>a>>b>>c>>d>>e>>f) || in>>extra)return false;
 Pos z;int y=7,x=0,kings[2]={},pieces[2]={},pawns[2]={};
 for(char ch:a){
  if(ch=='/'){if(x!=8 || y<=0)return false;--y;x=0;continue;}
  if(ch>='1' && ch<='8'){x+=ch-'0';if(x>8)return false;continue;}
  int p=0;for(int i=1;i<=6;i++)if(letters[i]==toupper((unsigned char)ch))p=i;
  if(!p || x>=8 || (p==P && (y==0 || y==7)))return false;
  int sign=isupper((unsigned char)ch)?1:-1; int k=sign<0; pieces[k]++;if(p==P)pawns[k]++;
  if(p==K){kings[k]++;z.king[k]=y*8+x;}
  z.board[y*8+x++]=sign*p;
 }
 if(y || x!=8 || kings[0]!=1 || kings[1]!=1 || pieces[0]>16 || pieces[1]>16 || pawns[0]>8 || pawns[1]>8 || (b!="w" && b!="b"))return false;
 z.side=b=="w"?1:-1; z.castle=0;
 if(c!="-")for(char ch:c){auto i=std::string("KQkq").find(ch);if(i>3 || z.castle&(1<<i))return false;int sign=i<2?1:-1;
  if(z.board[i<2?4:60]!=sign*K || z.board[std::array<int,4>{7,0,63,56}[i]]!=sign*R)return false;
  z.castle|=1<<i;
 }
 z.ep=fromSquare(d);if(d!="-" && (z.ep<0 || z.ep/8!=(z.side==1?5:2) || z.board[z.ep] || z.board[z.ep-8*z.side]!=-z.side*P || z.board[z.ep+8*z.side]))return false;
 auto number=[](const std::string& a,int max,int& out){out=0;if(a.empty() || a.size()>6)return false;for(char ch:a){if(ch<'0'||ch>'9')return false;out=out*10+ch-'0';}return out<=max;};
 if(!number(e,99999,z.half)||!number(f,999999,z.full)||!z.full||(z.ep>=0 && z.half!=0) || z.attacked(z.king[z.side>0],z.side))return false;
 out=z;return true;
}
Pos start(){Pos p;Pos::parse("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",p);return p;}
uint64_t perft(const Pos& p,int d){if(d<=0)return 1;auto m=p.legal();if(d==1)return m.n;uint64_t n=0;for(auto x:m)n+=perft(p.next(x),d-1);return n;}
std::string san(const Pos& p,Move m){
 std::string r;int t=abs(p.board[m.from]);bool cap=p.board[m.to] || (t==P && m.to==p.ep);
 if(t==K && abs(m.from-m.to)==2)r=m.to>m.from?"O-O":"O-O-O";
 else{
  if(t!=P){r+=letters[t];bool another=false,sameFile=false,sameRank=false;
   for(auto a:p.legal())if(a.from!=m.from && a.to==m.to && p.board[a.from]==p.board[m.from]){another=true;sameFile|=(a.from&7)==(m.from&7);sameRank|=(a.from>>3)==(m.from>>3);}
   if(another){if(!sameFile || sameRank)r+=square(m.from)[0];if(sameFile)r+=square(m.from)[1];}
  }else if(cap)r+=square(m.from)[0];
  if(cap)r+='x';r+=square(m.to);if(m.prom){r+='=';r+=letters[m.prom];}
 }
 Pos b=p.next(m);if(b.check())r+=b.legal().n?'+':'#';return r;
}
void Game::play(Move m){importedResult="*";notation.push_back(san(pos(),m));played.push_back(m);positions.push_back(pos().next(m));}
void Game::undo(){if(played.empty())return;importedResult="*";played.pop_back();positions.pop_back();notation.pop_back();}
int Game::repeats() const{uint64_t h=pos().hash();int count=0;for(size_t i=positions.size();i>0;i--){if(positions.size()-i>size_t(pos().half))break;if(positions[i-1].hash()==h)count++;}return count;}
std::string Game::outcome() const{if(!pos().legal().n)return pos().check()?(pos().side>0?"Black wins by checkmate":"White wins by checkmate"):"Draw by stalemate";if(pos().dead())return "Draw by insufficient material";if(repeats()>=5)return "Draw by fivefold repetition";if(pos().half>=150)return "Draw by the 75-move rule";return "";}
bool Game::claimWith(Move m) const{auto next=pos().next(m);if(next.half>=100)return true;int n=1;auto h=next.hash();for(size_t i=positions.size();i>0;i--){if(positions.size()+1-i>size_t(next.half))break;if(positions[i-1].hash()==h)n++;}return n>=3;}
std::string Game::pgn(std::string result) const{
 if(result.empty()){auto o=outcome();result=o.empty()?importedResult:o[0]=='D'?"1/2-1/2":o[0]=='W'?"1-0":"0-1";}
 std::ostringstream s;s<<"[Event \"Pocket Chess\"]\n[Site \"Offline\"]\n[Date \"????.??.??\"]\n[Round \"?\"]\n[White \"White\"]\n[Black \"Black\"]\n[Result \""<<result<<"\"]\n";
 if(positions[0].fen()!=start().fen())s<<"[SetUp \"1\"]\n[FEN \""<<positions[0].fen()<<"\"]\n";
 s<<'\n';for(size_t i=0;i<notation.size();i++){const auto& p=positions[i];if(p.side>0 || i==0)s<<p.full<<(p.side>0?". ":"... ");s<<notation[i]<<' ';if(i%12==11)s<<'\n';}s<<result<<'\n';return s.str();
}
static bool isResult(const std::string& t){return t=="*" || t=="1-0" || t=="0-1" || t=="1/2-1/2";}
static std::string canonical(std::string t){for(char& ch:t)if(ch=='0')ch='O';while(!t.empty() && std::string("+#!?").find(t.back())!=std::string::npos)t.pop_back();return t;}
bool Game::loadPGN(const std::string& s,Game& target){
 if(s.size()>262144)return false;Game g;size_t i=0;int variation=0;bool moved=false,done=false;std::string header;
 if(s.size()>=3 && s.compare(0,3,"\xef\xbb\xbf")==0)i=3;
 while(i<s.size()){
  char ch=s[i];if(isspace((unsigned char)ch)){i++;continue;}
  if(ch=='{' || ch==';' || ch=='%'){auto end=s.find(ch=='{'?'}':'\n',i+1);if(end==std::string::npos){if(ch=='{')return false;break;}i=end+1;continue;}
  if(ch=='('){if(done)return false;variation++;i++;continue;}if(ch==')'){if(!variation)return false;variation--;i++;continue;}
  if(ch=='[' && !variation){if(moved || done)return false;auto q=s.find('"',i+1);if(q==std::string::npos)return false;
   auto name=s.substr(i+1,q-i-1);while(!name.empty() && isspace((unsigned char)name.back()))name.pop_back();
   std::string value;size_t j=q+1;for(;j<s.size() && s[j]!='"';j++){if(s[j]=='\\' && j+1<s.size())j++;value+=s[j];}if(j==s.size())return false;
   ++j;while(j<s.size() && isspace((unsigned char)s[j]))j++;if(j==s.size() || s[j]!=']')return false;
   if(name=="FEN" && !Pos::parse(value,g.positions.front()))return false;
   if(name=="Result" && isResult(value))header=value;i=j+1;continue;
  }
  if(ch=='$'){i++;while(i<s.size() && isdigit((unsigned char)s[i]))i++;continue;}
  size_t j=i;while(j<s.size() && !isspace((unsigned char)s[j]) && std::string("();{}$[").find(s[j])==std::string::npos)j++;
  if(j==i){if(!variation)return false;i++;continue;}
  std::string t=s.substr(i,j-i);i=j;if(variation)continue;if(done)return false;
  auto dot=t.find_last_of('.');if(dot!=std::string::npos && !t.empty() && (isdigit((unsigned char)t[0]) || t[0]=='.'))t=t.substr(dot+1);
  if(t.empty() || t=="e.p." || t=="ep")continue;
  if(isResult(t)){if(!header.empty() && header!=t)return false;g.importedResult=t;done=true;continue;}
  if(g.played.size()>=2048 || !g.outcome().empty())return false;
  auto token=canonical(t);Move match;for(auto m:g.pos().legal())if(canonical(san(g.pos(),m))==token){if(match)return false;match=m;}
  if(!match)return false;g.play(match);moved=true;
 }
 if(variation || (!done && !moved))return false;
 if(!done && !header.empty())g.importedResult=header;target=std::move(g);return true;
}
}
