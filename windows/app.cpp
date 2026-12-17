#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <cstring>
#include "uci.hpp"
#include "../review.hpp"
#include "../appearance.hpp"
#include "../drag.hpp"
#include "download.hpp"
using namespace chess;
static Session game;static Review review;static int cursor=-1;static bool isReview=false,darkUI=false;static Game reviewed;
static Drag drag;static int moveScroll=-1;static bool appearanceActive=false;
static std::thread installer;static std::atomic<bool> downloadCancel{false},downloadDone{false};static std::mutex downloadGuard;static std::wstring downloadNote;static std::filesystem::path installed,preferences;static int downloadPercent=-1;static bool installedOK=false;

static HINSTANCE inst;static HWND win;
static HBITMAP sprites[36];static HFONT title,body,small,bold,clockFace,pieceLabel;
static std::shared_ptr<UciInfo> uinfo;static std::wstring fenBox;
static int bx,by,cell,panel,panelW,hover=0,historyY=0,historyRows=0,historyTotal=0;
static bool claimIntent=false;
static COLORREF bg,ink,sub,paper,accent,line,buttonbg,chosen,border,problem,whiteInk;
static COLORREF clr(unsigned c){return RGB(c>>16,(c>>8)&255,c&255);}
static void colors(){
 bg=clr(darkUI?0x151c20:0xf4f1eb);ink=clr(darkUI?0xf0efde:0x1d2927);sub=clr(darkUI?0xb0c1bd:0x536660);
 paper=clr(darkUI?0x222e32:0xfffcf5);line=clr(darkUI?0x3a4b4d:0xd9ded3);accent=clr(darkUI?0x8ad9b9:0x185a49);
 buttonbg=clr(darkUI?0x29373b:0xf9f8f0);chosen=clr(darkUI?0x354f4e:0xe5eee2);
 border=clr(darkUI?0x596d6b:0x203935);problem=clr(darkUI?0xffb3a0:0x863d24);whiteInk=clr(darkUI?0x172521:0xfffdf7);
}
static void invalidate(){if(win)InvalidateRect(win,nullptr,FALSE);}
static void loadPreferences(){auto d=catalog::appDir();if(d.empty())return;std::error_code ec;std::filesystem::create_directories(d,ec);preferences=d/L"appearance.cfg";installed=d/L"Engines"/catalog::program;
 std::ifstream f(preferences);int theme=0,set=0,dark=0,s=1,m=1;std::string v;if(f>>v>>dark>>theme>>set>>s>>m && v=="pocket1"){
  darkUI=dark!=0;game.theme=std::clamp(theme,0,int(boards.size())-1);game.set=std::clamp(set,0,int(pieces.size())-1);game.sound=s!=0;game.dots=m!=0;
 }}
static void savePreferences(){if(preferences.empty())return;auto temp=preferences;temp+=L".tmp";std::ofstream f(temp);f<<"pocket1 "<<darkUI<<' '<<game.theme<<' '<<game.set<<' '<<game.sound<<' '<<game.dots<<'\n';f.close();if(f)MoveFileExW(temp.c_str(),preferences.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);}
struct Button{RECT r;int id;std::wstring caption;bool enabled;};static std::vector<Button> buttons;
enum {NEW=1001,UNDO,HINT,FLIP,CLAIM,SETTINGS,OPEN,SAVE,FEN,ENGINE,ABOUT,NWHITE=1100,NBLACK,NLOCAL,NANALYSIS,BUILTIN=1120,EXTERNAL,IDENTITY,REVIEW,PREV,NEXT,BACK,APPEAR,DLSTOCK,USESTOCK,CANCELDL,DARK,THEME=1200,SET=1210,LEVEL=1220,CLOCK=1230,SOUND=1240,DOTS,HIST=5000};
static std::wstring wstr(const std::string& s){if(s.empty())return L"";int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);if(!n)return std::wstring(s.begin(),s.end());std::wstring w(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),w.data(),n);return w;}
static std::string utf8(const std::wstring& w){if(w.empty())return {};int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);std::string s(n,0);WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),s.data(),n,nullptr,nullptr);return s;}
static void rect(HDC h,int x,int y,int w,int t,COLORREF c){RECT r{x,y,x+w,y+t};SetDCBrushColor(h,c);FillRect(h,&r,(HBRUSH)GetStockObject(DC_BRUSH));}
static void circle(HDC h,int x,int y,int d,COLORREF c){auto b=SelectObject(h,GetStockObject(DC_BRUSH));auto p=SelectObject(h,GetStockObject(NULL_PEN));SetDCBrushColor(h,c);Ellipse(h,x,y,x+d,y+d);SelectObject(h,p);SelectObject(h,b);}
static void text(HDC h,std::wstring s,int x,int y,int w,int ht,HFONT f,COLORREF c=ink,int align=DT_LEFT,bool wrap=false){
 RECT r{x,y,x+w,y+ht};SetBkMode(h,TRANSPARENT);SetTextColor(h,c);auto old=SelectObject(h,f);
 DrawTextW(h,s.data(),(int)s.size(),&r,align|DT_NOPREFIX|(wrap?DT_WORDBREAK:DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS));SelectObject(h,old);
}
static void outline(HDC h,int x,int y,int w,int ht,int n,COLORREF c){rect(h,x,y,w,n,c);rect(h,x,y+ht-n,w,n,c);rect(h,x,y,n,ht,c);rect(h,x+w-n,y,n,ht,c);}
static std::wstring clockText(int seconds){wchar_t s[32];swprintf(s,32,L"%d:%02d",seconds/60,seconds%60);return s;}
static void btn(HDC h,int id,const wchar_t* label,int x,int y,int w,int ht=33,bool enabled=true){
 buttons.push_back({{x,y,x+w,y+ht},id,label,enabled});bool primary=id==NEW;
 COLORREF fill=!enabled?paper:primary?(hover==id?clr(darkUI?0xa1e0c9:0x226f58):accent):(hover==id?chosen:buttonbg);
 rect(h,x,y,w,ht,fill);if(!primary)outline(h,x,y,w,ht,1,line);text(h,label,x+4,y,w-8,ht,bold,enabled?(primary?whiteInk:ink):sub,DT_CENTER);
}
static void drawPiece(HDC h,HDC image,int x,int y,int size,int pc,int set){if(!pc)return;int k=(pc>0?0:6)+abs(pc)-1;
 if(set<3 && sprites[12*set+k]){auto old=SelectObject(image,sprites[12*set+k]);AlphaBlend(h,x,y,size,size,image,0,0,96,96,BLENDFUNCTION{AC_SRC_OVER,0,255,AC_SRC_ALPHA});SelectObject(image,old);}
 else{int d=size*67/100;circle(h,x+(size-d)/2,y+(size-d)/2,d,pc>0?clr(0xfcf4da):clr(0x1d2927));text(h,std::wstring(1,L" PNBRQK"[abs(pc)]),x,y,size,size,size<38?small:pieceLabel,pc>0?clr(0x1d2927):clr(0xfcf4da),DT_CENTER);}
}
static const Game& currentGame(){return isReview?reviewed:game.game;}
static void moveList(HDC h,int x,int y,int pw,int ht,const Game& g,const Review::Snapshot& report){
 int num=g.played.size();bool startsBlack=g.positions.front().side<0;int n=(num+int(startsBlack)+1)/2;
 historyY=y;historyRows=std::max(0,(ht-y-38)/25);historyTotal=n;
 rect(h,x,y,pw,23,buttonbg);text(h,L"#",x+7,y,24,23,small,sub);int left=x+33,cw=(pw-37)/2;
 text(h,L"WHITE",left+6,y,cw,23,small,sub);text(h,L"BLACK",left+cw+6,y,cw,23,small,sub);y+=26;
 if(!n){text(h,L"Played moves appear here.",x+5,y,pw-10,30,small,sub);return;}
 int maxStart=std::max(0,n-historyRows),focus=cursor<0?num-1:cursor-1;
 int from=moveScroll<0?(cursor<0?maxStart:std::clamp((focus+(startsBlack?1:0))/2-historyRows/2,0,maxStart)):std::clamp(moveScroll,0,maxStart);
 for(int k=from;k<std::min(n,from+historyRows);k++,y+=25){
  int a=k*2-int(startsBlack);rect(h,x,y,pw,24,(k%2)?buttonbg:paper);
  int moveNumber=g.positions[std::max(0,a)].full;text(h,std::to_wstring(moveNumber),x+7,y,24,24,small,sub);
  for(int col=0;col<2;col++){int idx=a+col,xx=left+cw*col;if(idx<0 || idx>=num)continue;
   bool on=idx==focus;int id=HIST+idx;buttons.push_back({{xx,y,xx+cw,y+24},id,L"",true});
   if(on||hover==id)rect(h,xx,y,cw,24,chosen);if(on)rect(h,xx,y,2,24,accent);
   auto t=wstr(g.notation[idx]);if(idx<int(report.moves.size())){auto& grade=report.moves[idx];t+=wstr(grade.glyph+"  "+grade.label);}
   text(h,t,xx+6,y,cw-8,24,on?bold:body,on?accent:ink);
  }
 }
 if(n>historyRows && historyRows>0){int trackH=historyRows*25,grab=std::max(10,trackH*historyRows/n);int start=historyY+26+(trackH-grab)*from/std::max(1,maxStart);rect(h,x+pw-3,historyY+26,3,trackH,line);rect(h,x+pw-3,start,3,grab,sub);}
}
static void paintAppearance(HDC h,int w,int ht);
static void draw(HDC h,int w,int ht){
 colors();buttons.clear();historyRows=0;if(appearanceActive){paintAppearance(h,w,ht);return;}rect(h,0,0,w,ht,bg);
 const int margin=22,gap=24;panelW=std::max(265,std::min(400,w*40/100));
 cell=std::max(32,std::min((w-2*margin-gap-panelW-21)/8,(ht-150)/8));int span=cell*8;
 bx=margin+18;by=101;panel=bx+span+gap;
 text(h,L"POCKET CHESS",margin,15,360,45,title);
 text(h,L"OFFLINE  /  PLAY & STUDY",margin+2,56,355,15,small,accent);
 text(h,L"V1.1",w-margin-60,23,60,28,bold,sub,DT_RIGHT);
 auto rs=isReview?review.snapshot():Review::Snapshot{};const auto& shown=currentGame();int ply=cursor<0?int(shown.played.size()):std::min(cursor,int(shown.played.size()));
 const auto& p=shown.positions[ply];Move last=ply?shown.played[ply-1]:Move{};
 int check=p.check()?p.king[p.side<0]:-1;int barX=bx-15;int eval=cursor>=0?(cursor && cursor<=int(rs.moves.size())?rs.moves[cursor-1].cp:0):game.report.cp;double share=0.5+0.47*std::tanh(eval/440.0);int white=std::clamp(int(span*share),2,span-2);
 rect(h,barX,by,9,span,clr(0x182124));rect(h,barX+1,game.flip?by+1:by+span-white,7,white-1,RGB(253,250,231));
 outline(h,bx-1,by-1,span+2,span+2,1,border);
 HDC image=CreateCompatibleDC(h);
 for(int v=0;v<64;v++){
  int row=v/8,col=v%8;int sq=game.flip?row*8+7-col:(7-row)*8+col,x=bx+cell*col,y=by+cell*row;bool dusky=(row+col)%2;
  COLORREF fill=clr(dusky?boards[game.theme].dark:boards[game.theme].light);
  if(sq==last.from || sq==last.to)fill=dusky?RGB(169,171,81):RGB(216,214,141);
  if(sq==check)fill=RGB(226,126,108);
  if(cursor<0 && sq==game.selected)fill=RGB(94,181,146);
  if(cursor<0 && game.hint && (sq==game.hint.from||sq==game.hint.to))fill=RGB(118,185,197);
  rect(h,x,y,cell,cell,fill);
  int pc=p.board[sq];if(pc && (!drag.engaged() || drag.hide!=sq || cursor>=0))drawPiece(h,image,x,y,cell,pc,game.set);
  bool target=false;for(auto m:game.options)if(m.to==sq){target=true;break;}
  if(cursor<0 && (game.dots || drag.phase==Drag::Held) && target){if(pc)outline(h,x+2,y+2,cell-4,cell-4,3,accent);else{int d=std::max(8,cell/5);circle(h,x+(cell-d)/2,y+(cell-d)/2,d,accent);}}
  if(col==0)text(h,std::wstring(1,L'1'+sq/8),x+3,y+1,20,15,small,clr(0x172823));
  if(row==7)text(h,std::wstring(1,L'a'+sq%8),x+cell-16,y+cell-16,13,14,small,clr(0x172823),DT_RIGHT);
 }
 if(cursor<0 && drag.engaged()){int sz=cell+(drag.phase==Drag::Held?8:4);int x=int(drag.x)-sz/2,y=int(drag.y)-sz/2;circle(h,x+9,y+13,sz-14,clr(darkUI?0x2d4e4a:0x6a8a74));drawPiece(h,image,x,y,sz,drag.piece,game.set);}
 DeleteDC(image);
 bool hasClock=cursor<0 && game.enabledClock();int lower=by+span+9;
 text(h,game.flip?L"BLACK":L"WHITE",bx,lower,100,25,bold,ink);
 if(hasClock)text(h,clockText(game.getTime(game.flip?-1:1)),bx+span-110,lower,110,25,clockFace,ink,DT_RIGHT);
 text(h,game.flip?L"WHITE":L"BLACK",bx,by-25,100,20,bold,ink);
 if(hasClock)text(h,clockText(game.getTime(game.flip?1:-1)),bx+span-110,by-25,110,20,clockFace,ink,DT_RIGHT);
 int y=by,x=panel,pw=std::min(panelW,w-panel-margin);rect(h,x-10,y-1,pw+20,ht-y-16,paper);
 if(cursor>=0){
  text(h,isReview?L"GAME REVIEW":L"MOVE HISTORY",x,y,pw,20,small,accent);y+=23;
  text(h,L"Move "+std::to_wstring(cursor)+L" of "+std::to_wstring(shown.played.size()),x,y,pw,27,bold);y+=31;
  int b=(pw-12)/3;btn(h,PREV,L"Previous",x,y,b,32,cursor>0);btn(h,NEXT,L"Next",x+b+6,y,b,32,cursor<int(shown.played.size()));btn(h,BACK,isReview?L"Back":L"Live",x+2*(b+6),y,pw-2*(b+6));y+=40;
  if(isReview){
   text(h,wstr("White "+Review::accuracy(rs.moves,shown,1)+"   /   Black "+Review::accuracy(rs.moves,shown,-1)),x,y,pw,22,bold);y+=23;
   std::wstring progress=rs.complete?L"Review finished":L"Reviewing "+std::to_wstring(rs.moves.size())+L" / "+std::to_wstring(shown.played.size());
   text(h,progress,x,y,pw,19,small,sub);y+=20;
   text(h,L"Engine estimates, not Chess.com's formula.",x,y,pw,25,small,sub,DT_LEFT,true);y+=26;
   if(!rs.issue.empty()){text(h,wstr(rs.issue),x,y,pw,34,small,problem,DT_LEFT,true);y+=35;}
   if(cursor && cursor<=int(rs.moves.size())){const auto& a=rs.moves[cursor-1];auto score=a.mate?(a.cp>0?L"White has mate":L"Black has mate"):std::to_wstring(a.cp)+L" cp";text(h,wstr(a.san+a.glyph+"  /  "+a.label)+L"  /  "+score,x,y,pw,24,bold,accent);y+=26;}
  }
  moveList(h,x,y,pw,ht,shown,rs);return;
 }
 const wchar_t* modes[]={L"VS ENGINE  /  YOU ARE WHITE",L"VS ENGINE  /  YOU ARE BLACK",L"LOCAL  /  TWO PLAYERS",L"STUDY  /  ANALYSIS"};
 text(h,modes[game.mode],x,y,pw,19,small,accent);y+=21;
 text(h,wstr(game.status()),x,y,pw,28,bold);y+=31;
 int b=(pw-6)/2;
 btn(h,NEW,L"New game",x,y,b);btn(h,ENGINE,L"Engine",x+b+6,y,pw-b-6);y+=38;
 btn(h,UNDO,L"Undo",x,y,b,32,!game.game.played.empty());btn(h,HINT,L"Hint / analyze",x+b+6,y,pw-b-6,32,game.end.empty() && !game.aiTurn());y+=37;
 btn(h,FLIP,L"Flip board",x,y,b,32);btn(h,APPEAR,L"Appearance",x+b+6,y,pw-b-6,32);y+=37;
 int thirds=(pw-10)/3;btn(h,OPEN,L"Open PGN",x,y,thirds,31);btn(h,SAVE,L"Save PGN",x+thirds+5,y,thirds,31);btn(h,FEN,L"Load FEN",x+2*(thirds+5),y,pw-2*(thirds+5),31);y+=36;
 btn(h,REVIEW,L"Review game",x,y,b,32,!game.game.played.empty());btn(h,SETTINGS,L"Settings",x+b+6,y,pw-b-6,32);y+=37;
 if(game.canClaim()||claimIntent){btn(h,CLAIM,claimIntent?L"Cancel claim":L"Claim draw",x,y,pw,32);y+=37;}
 if(ht-y<95)return;
 rect(h,x,y+2,pw,1,line);y+=8;
 std::wstring score=L"No evaluation yet";
 if(game.busy())score=L"Engine thinking...";
 else if(game.report.move){if(game.report.mate)score=game.report.cp>0?L"White has mate":L"Black has mate";
  else {wchar_t t[64];swprintf(t,64,L"%+.2f   /   depth %d",game.report.cp/100.0,game.report.depth);score=t;}}
 text(h,L"EVALUATION",x,y,pw,16,small,accent);y+=16;text(h,score,x,y,pw,23,bold);y+=23;
 if(!game.note.empty()){text(h,wstr(game.note),x,y,pw,31,small,problem,DT_LEFT,true);y+=32;}
 else if(!game.report.pv.empty()){text(h,wstr(game.report.pv),x,y,pw,18,small,sub);y+=19;}
 if(installer.joinable()){
  std::lock_guard<std::mutex> lock(downloadGuard);text(h,downloadNote+(downloadPercent>=0?L"  "+std::to_wstring(downloadPercent)+L"%":L""),x,y,pw,19,small,accent);y+=21;
  btn(h,CANCELDL,L"Cancel download",x,y,pw,28,!downloadCancel);y+=32;
 }
 moveList(h,x,y+6,pw,ht,game.game,rs);

}
static void sound(){if(game.sound)MessageBeep(MB_OK);}
static void popup(HMENU m,int x,int y){POINT p{x,y};ClientToScreen(win,&p);TrackPopupMenu(m,TPM_LEFTALIGN|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);DestroyMenu(m);}
static void menu(HMENU m,int id,const wchar_t* label,bool checked=false){AppendMenuW(m,MF_STRING|(checked?MF_CHECKED:0),id,label);}
static std::wstring file(bool save,bool engine){wchar_t p[4096]{};if(save)wcscpy(p,L"game.pgn");OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=win;o.lpstrFile=p;o.nMaxFile=4096;
 o.lpstrFilter=engine?L"UCI engine executable (*.exe)\0*.exe\0\0":L"Portable Game Notation (*.pgn)\0*.pgn\0All files\0*.*\0\0";
 o.lpstrDefExt=engine?L"exe":L"pgn";o.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_EXPLORER|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 if(!(save?GetSaveFileNameW(&o):GetOpenFileNameW(&o)))return {};return p;
}
static INT_PTR CALLBACK FenDialog(HWND dlg,UINT msg,WPARAM wp,LPARAM){
 if(msg==WM_INITDIALOG){SetDlgItemTextW(dlg,201,fenBox.c_str());SendDlgItemMessageW(dlg,201,EM_LIMITTEXT,300,0);return TRUE;}
 if(msg==WM_COMMAND){if(LOWORD(wp)==IDCANCEL){EndDialog(dlg,0);return TRUE;}if(LOWORD(wp)==IDOK){wchar_t t[450];GetDlgItemTextW(dlg,201,t,450);Pos p;if(!Pos::parse(utf8(t),p)){MessageBoxW(dlg,L"This is not a valid FEN position. Check the board and all six fields.",L"Can't load FEN",MB_OK|MB_ICONWARNING);return TRUE;}fenBox=t;EndDialog(dlg,1);return TRUE;}}
 return FALSE;
}
static void styleFrame(HWND h){using Set=int (WINAPI*)(HWND,DWORD,LPCVOID,DWORD);static HMODULE d=LoadLibraryW(L"dwmapi.dll");static auto f=d?reinterpret_cast<Set>(GetProcAddress(d,"DwmSetWindowAttribute")):nullptr;BOOL use=darkUI;if(f && FAILED(f(h,20,&use,sizeof(use))))f(h,19,&use,sizeof(use));}
static std::vector<Button> appearanceHits;
static void paintAppearance(HDC h,int w,int ht){
 colors();appearanceHits.clear();rect(h,0,0,w,ht,bg);const int m=std::max(22,(w-700)/2),g=9,area=w-2*m;
 auto tile=[&](int id,int x,int y,int ww,int hh,const std::wstring& name,bool active){
  RECT r{x,y,x+ww,y+hh};appearanceHits.push_back({r,id,name,true});rect(h,x,y,ww,hh,active?chosen:paper);outline(h,x,y,ww,hh,active?2:1,active?accent:line);};
 text(h,L"Appearance",m,12,270,38,title);text(h,L"Changes apply instantly and are saved.",m,51,area,22,body,sub);
 tile(DARK,w-m-148,21,148,34,L"",darkUI);text(h,darkUI?L"Dark mode: on":L"Dark mode: off",w-m-146,21,144,34,bold,ink,DT_CENTER);
 text(h,L"PIECE SET",m,86,area,18,small,accent);int y=111,cw=(area-3*g)/4;
 HDC image=CreateCompatibleDC(h);
 for(int i=0;i<4;i++){int x=m+i*(cw+g);auto label=wstr(pieces[i]);tile(SET+i,x,y,cw,111,label,i==game.set);
  int sz=std::min(47,(cw-20)/2),l=x+(cw-2*sz)/2;rect(h,l,y+12,sz,sz,clr(boards[game.theme].dark));rect(h,l+sz,y+12,sz,sz,clr(boards[game.theme].light));
  drawPiece(h,image,l,y+12,sz,K,i);drawPiece(h,image,l+sz,y+12,sz,-N,i);text(h,label,x+4,y+74,cw-8,24,bold,ink,DT_CENTER);}
 text(h,L"BOARD COLORS",m,241,area,19,small,accent);
 for(int i=0;i<8;i++){int x=m+(i%4)*(cw+g),yy=268+(i/4)*104;auto label=wstr(boards[i].name);tile(THEME+i,x,yy,cw,95,label,i==game.theme);
  int sz=std::min(22,(cw-16)/4),l=x+(cw-4*sz)/2;for(int a=0;a<2;a++)for(int b=0;b<4;b++)rect(h,l+b*sz,yy+10+a*sz,sz,sz,clr((a+b)%2?boards[i].dark:boards[i].light));
  drawPiece(h,image,l+sz,yy+10,sz,-P,game.set);drawPiece(h,image,l+2*sz,yy+10+sz,sz,P,game.set);text(h,label,x+3,yy+60,cw-6,25,bold,ink,DT_CENTER);}
 tile(IDCANCEL,w-m-112,486,112,34,L"Done",true);text(h,L"Done",w-m-110,486,108,34,bold,accent,DT_CENTER);DeleteDC(image);
}
static void appearanceClick(int x,int y){for(auto a:appearanceHits)if(PtInRect(&a.r,POINT{x,y})){
 if(a.id==IDCANCEL){appearanceActive=false;invalidate();return;}
 if(a.id==DARK){darkUI=!darkUI;styleFrame(win);}else if(a.id>=THEME && a.id<THEME+8)game.theme=a.id-THEME;else if(a.id>=SET && a.id<SET+4)game.set=a.id-SET;
 savePreferences();invalidate();return;
 }}
static void selectEngine(const std::wstring& p){game.changedSearch();uinfo=std::make_shared<UciInfo>();game.external=uciEngine(p,uinfo);game.setExternal(true);if(!game.aiTurn()&&game.end.empty())game.analyze();}
static void dlStatus(int n,const std::wstring& s){std::lock_guard<std::mutex> lock(downloadGuard);downloadNote=s;downloadPercent=n;}
static void beginDownload(){
 if(installer.joinable() || installed.empty())return;
 if(MessageBoxW(win,L"Download Stockfish 17.1 from the official GitHub release (about 65 MB)? Pocket Chess will check the package and run a UCI test before adding it. No recurring downloads.",L"Engine catalog",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
 downloadCancel=false;downloadDone=false;installedOK=false;dlStatus(-1,L"Connecting to GitHub...");
 installer=std::thread([]{
  std::error_code ec;auto folder=installed.parent_path();std::filesystem::create_directories(folder,ec);
  auto token=std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());auto zip=folder/(token+L".zip.part"),tmp=folder/(token+L".exe");
  try{
   std::wstring err=ec?L"Couldn't create the engine folder.":catalog::download(zip,downloadCancel,dlStatus);
   if(err.empty() && !downloadCancel){dlStatus(-1,L"Verifying and unpacking...");err=catalog::unpack(zip,tmp);}
   if(err.empty() && !downloadCancel){dlStatus(-1,L"Testing the UCI engine...");std::string uciError;auto info=std::make_shared<UciInfo>();chess::Result t;
    {auto ext=uciEngine(tmp.wstring(),info);t=ext(Game{},1,false,downloadCancel,uciError);}
    if(!t.move && !downloadCancel)err=L"Stockfish did not pass the UCI test on this computer.";
   }
   if(err.empty() && !downloadCancel){if(!MoveFileExW(tmp.c_str(),installed.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))err=L"Couldn't move the verified engine into its folder.";else installedOK=true;}
   dlStatus(-1,installedOK?L"Stockfish installed and selected.":downloadCancel?L"Download canceled.":err);
  }catch(...){dlStatus(-1,L"Could not install Stockfish. Nothing was selected.");}
  std::filesystem::remove(zip,ec);std::filesystem::remove(tmp,ec);downloadDone=true;
 });
}

static void command(int id,int x=0,int y=0){
 if(id>=HIST){int i=id-HIST;if(i>=0&&i<int(currentGame().played.size())){cursor=i+1;drag.clear();moveScroll=-1;}return;}
 if(id>=NWHITE && id<=NANALYSIS){claimIntent=false;game.reset(id-NWHITE);drag.clear();moveScroll=-1;return;}
 if(id>=LEVEL && id<LEVEL+6){game.level=id-LEVEL;game.changedSearch();if(game.usingExternal()&&!game.aiTurn())game.analyze();return;}
 if(id>=CLOCK && id<CLOCK+6){game.clock=id-CLOCK;game.clockReset();game.note="Clock restarted from the selected time control.";return;}
 switch(id){
 case REVIEW:if(!game.game.played.empty()){reviewed=game.game;cursor=0;isReview=true;moveScroll=-1;review.start(reviewed,game.usingExternal()?game.external:External{},game.level);}break;
 case PREV:if(cursor>0)cursor--;moveScroll=-1;break;case NEXT:if(cursor>=0 && cursor<int(currentGame().played.size()))cursor++;moveScroll=-1;break;case BACK:review.stop();isReview=false;cursor=-1;moveScroll=-1;break;
 case APPEAR:appearanceActive=true;drag.clear();break;case DLSTOCK:beginDownload();break;case CANCELDL:downloadCancel=true;break;
 case USESTOCK:if(!installed.empty())selectEngine(installed.wstring());break;
 case NEW:{auto m=CreatePopupMenu();menu(m,NWHITE,L"Play engine as White",game.mode==0);menu(m,NBLACK,L"Play engine as Black",game.mode==1);menu(m,NLOCAL,L"Two players on this device",game.mode==2);menu(m,NANALYSIS,L"Analysis board",game.mode==3);popup(m,x,y);break;}
 case UNDO:game.undo();claimIntent=false;break;case HINT:game.analyze();break;case FLIP:game.flip=!game.flip;break;
 case CLAIM:if(claimIntent){claimIntent=false;game.note.clear();}else if(!game.claim() && game.canClaim()){claimIntent=true;game.note="Select the intended move to claim the draw.";}break;
 case SETTINGS:{auto m=CreatePopupMenu(),clocks=CreatePopupMenu();
  const wchar_t* c[]={L"No clock",L"1 minute",L"3 minutes",L"5 minutes",L"10 minutes",L"15 minutes + 10 seconds"};
  for(int i=0;i<6;i++)menu(clocks,CLOCK+i,c[i],game.clock==i);AppendMenuW(m,MF_POPUP,(UINT_PTR)clocks,L"Time control");menu(m,SOUND,L"Move sound",game.sound);menu(m,DOTS,L"Legal move markers",game.dots);menu(m,ABOUT,L"About");popup(m,x,y);break;}
 case SOUND:game.sound=!game.sound;savePreferences();break;case DOTS:game.dots=!game.dots;savePreferences();break;
 case ENGINE:{auto m=CreatePopupMenu(),levels=CreatePopupMenu();const wchar_t* l[]={L"1  Beginner",L"2  Casual",L"3  Club",L"4  Strong",L"5  Expert",L"6  Maximum"};for(int i=0;i<6;i++)menu(levels,LEVEL+i,l[i],game.level==i);
  menu(m,BUILTIN,L"Built-in engine",!game.usingExternal());menu(m,EXTERNAL,L"Import a local UCI engine...");
  std::error_code ec;if(!installed.empty() && std::filesystem::is_regular_file(installed,ec))menu(m,USESTOCK,L"Use installed Stockfish 17.1");
  else if(!installer.joinable() && !installed.empty())menu(m,DLSTOCK,L"Download Stockfish 17.1 (65 MB)...");
  if(uinfo)menu(m,IDENTITY,L"External engine details");AppendMenuW(m,MF_POPUP,(UINT_PTR)levels,L"Strength level");popup(m,x,y);break;}
 case BUILTIN:game.setExternal(false);game.external={};break;
 case EXTERNAL:{auto p=file(false,true);if(p.empty())break;
  if(MessageBoxW(win,L"This runs the selected program on your computer. Only choose a chess engine executable you trust. Run it now?",L"Use external UCI engine",MB_OKCANCEL|MB_ICONWARNING)!=IDOK)break;
  selectEngine(p);break;}
 case IDENTITY:{if(!uinfo)break;std::wstring a;{std::lock_guard<std::mutex> lock(uinfo->lock);a=wstr(uinfo->name)+L"\n"+wstr(uinfo->author)+L"\n"+wstr(uinfo->strength);}if(a==L"\n\n")a=L"No engine identity received.";MessageBoxW(win,a.c_str(),L"External engine details",MB_OK);break;}
 case OPEN:{auto p=file(false,false);if(p.empty())break;std::ifstream in(std::filesystem::path(p),std::ios::binary);std::string s(262145,'\0');in.read(s.data(),s.size());s.resize(in.gcount());Game g;if(!Game::loadPGN(s,g))MessageBoxW(win,L"Could not read a standard PGN main line (limit 256 KB / 2,048 plies).",L"Can't open PGN",MB_OK|MB_ICONWARNING);else{game.install(std::move(g));claimIntent=false;game.note="PGN loaded. Select a move in the history to replay it.";}break;}
 case SAVE:{auto p=file(true,false);if(p.empty())break;std::ofstream out(std::filesystem::path(p),std::ios::binary);out<<game.game.pgn(game.gameResult());out.close();if(!out)MessageBoxW(win,L"The file could not be saved.",L"Can't save PGN",MB_OK|MB_ICONWARNING);else game.note="PGN saved.";break;}
 case FEN:{fenBox=wstr(game.game.pos().fen());if(DialogBoxParamW(inst,MAKEINTRESOURCEW(200),win,FenDialog,0)==1){Game g;Pos::parse(utf8(fenBox),g.positions.front());game.install(std::move(g));claimIntent=false;}break;}
 case ABOUT:MessageBoxW(win,L"Pocket Chess 1.1\n\nOffline except when you download an engine. Standard chess. White-positive evaluation.\nChessnut art: Alexis Luengas, Apache 2.0.\n\nCtrl+N new game, Ctrl+Z undo, Ctrl+O open, Ctrl+S save.",L"About Pocket Chess",MB_OK);break;
 }
}
static int boardAt(int x,int y){if(cell<1 || x<bx || y<by || x>=bx+8*cell || y>=by+8*cell)return -1;int r=(y-by)/cell,c=(x-bx)/cell;return game.flip?r*8+7-c:(7-r)*8+c;}
static POINT midpoint(int s){int r=game.flip?s/8:7-s/8,c=game.flip?7-s%8:s%8;return {bx+c*cell+cell/2,by+r*cell+cell/2};}
static bool finish(Moves m,int x,int y){
 if(!m.n)return false;Move chosen=m.v[0];
 if(m.n>1){auto menuHandle=CreatePopupMenu();for(int i=0;i<m.n;i++)menu(menuHandle,1+i, m.v[i].prom==Q?L"Queen":m.v[i].prom==R?L"Rook":m.v[i].prom==B?L"Bishop":L"Knight");POINT p{x,y};ClientToScreen(win,&p);int i=TrackPopupMenu(menuHandle,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,win,nullptr);DestroyMenu(menuHandle);if(!i)return false;chosen=m.v[i-1];}
 if(claimIntent){if(game.claimMove(chosen))claimIntent=false;else game.note="That move would not allow a draw claim. Try another move or cancel.";return false;}
 if(game.play(chosen)){drag.piece=game.game.pos().board[chosen.to];sound();moveScroll=-1;return true;}return false;
}
static void click(int x,int y){for(auto b:buttons)if(b.enabled && PtInRect(&b.r,POINT{x,y})){command(b.id,b.r.left,b.r.bottom);return;}
 if(cursor>=0)return;int sq=boardAt(x,y);if(sq>=0)finish(game.choose(sq),x,y);
}
static void drop(int x,int y){
 int s=boardAt(x,y),origin=drag.origin,piece=drag.piece;Moves m;for(auto a:game.options)if(a.to==s)m.add(a.from,a.to,a.prom);
 if(GetCapture()==win)ReleaseCapture();
 bool good=finish(m,x,y);int hidden=good?s:origin;auto d=midpoint(hidden);drag.x=x;drag.y=y;drag.piece=good?game.game.pos().board[s]:piece;
 drag.glide(hidden,d.x,d.y,double(GetTickCount64()),good);SetTimer(win,2,16,nullptr);
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_GETMINMAXINFO:{auto p=(MINMAXINFO*)lp;p->ptMinTrackSize={665,603};return 0;}
 case WM_PAINT:{PAINTSTRUCT ps;HDC target=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);if(r.right>0&&r.bottom>0){HDC mem=CreateCompatibleDC(target);HBITMAP b=CreateCompatibleBitmap(target,r.right,r.bottom);auto old=SelectObject(mem,b);draw(mem,r.right,r.bottom);BitBlt(target,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(b);DeleteDC(mem);}EndPaint(h,&ps);return 0;}
 case WM_LBUTTONDOWN:{if(appearanceActive)return 0;int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp),sq=boardAt(x,y);if(cursor<0 && sq>=0 && !game.aiTurn() && game.end.empty() && game.game.pos().board[sq]*game.game.pos().side>0){drag.down(sq,game.game.pos().board[sq],x,y);SetCapture(h);}return 0;}
 case WM_MOUSEMOVE:{if(appearanceActive)return 0;int id=0;POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
  if(drag.motion(p.x,p.y,6) && game.selected!=drag.origin)game.choose(drag.origin);
  if(drag.phase==Drag::Held){InvalidateRect(h,nullptr,FALSE);return 0;}
  for(auto b:buttons)if(b.enabled && PtInRect(&b.r,p))id=b.id;if(id!=hover){hover=id;InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_LBUTTONUP:{int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);if(appearanceActive){appearanceClick(x,y);return 0;}if(drag.phase==Drag::Held){drop(x,y);}else{drag.clear();if(GetCapture()==h)ReleaseCapture();click(x,y);}InvalidateRect(h,nullptr,FALSE);return 0;}
 case WM_CAPTURECHANGED:if(drag.phase==Drag::Held||drag.phase==Drag::Pressed){drag.clear();InvalidateRect(h,nullptr,FALSE);}return 0;
 case WM_MOUSEWHEEL:{POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);if(p.x>=panel && p.y>=historyY && historyRows>0){int max=std::max(0,historyTotal-historyRows);if(moveScroll<0)moveScroll=cursor<0?max:std::clamp((cursor-1)/2-historyRows/2,0,max);moveScroll=std::clamp(moveScroll-(GET_WHEEL_DELTA_WPARAM(wp)>0?3:-3),0,max);InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_COMMAND:command(LOWORD(wp));InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_KEYDOWN:if(appearanceActive){if(wp==VK_ESCAPE){appearanceActive=false;invalidate();}return 0;}if(cursor>=0){if(wp==VK_LEFT)command(PREV);if(wp==VK_RIGHT)command(NEXT);if(wp==VK_ESCAPE)command(BACK);InvalidateRect(h,nullptr,FALSE);return 0;}if(GetKeyState(VK_CONTROL)<0){if(wp=='N')command(NEW,panel,114);if(wp=='Z')command(UNDO);if(wp=='O')command(OPEN);if(wp=='S')command(SAVE);InvalidateRect(h,nullptr,FALSE);return 0;}break;
 case WM_TIMER:{if(wp==2){drag.tick(double(GetTickCount64()));if(!drag.engaged())KillTimer(h,2);InvalidateRect(h,nullptr,FALSE);return 0;}
  bool installChange=false;if(downloadDone && installer.joinable()){installer.join();std::wstring n;{std::lock_guard<std::mutex> lock(downloadGuard);n=downloadNote;}if(installedOK)selectEngine(installed.wstring());game.note=utf8(n);downloadDone=false;installChange=true;}
  bool was=game.busy();int prev=game.getTime(game.game.pos().side);auto old=game.end.empty();bool moved=game.tick();if(moved)sound();if(installChange||installer.joinable()||cursor>=0||was||game.busy()||moved||prev!=game.getTime(game.game.pos().side)||old!=game.end.empty())InvalidateRect(h,nullptr,FALSE);return 0;}
 case WM_CLOSE:if(installer.joinable() && !downloadDone){downloadCancel=true;game.note="Stopping the engine download. Close again once it stops.";InvalidateRect(h,nullptr,FALSE);return 0;}DestroyWindow(h);return 0;
 case WM_DESTROY:KillTimer(h,1);KillTimer(h,2);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,wp,lp);
}
static HFONT font(int size,int weight,const wchar_t* face=L"Segoe UI"){return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int cmd){
 inst=h;SetProcessDPIAware();loadPreferences();title=font(33,FW_BOLD);body=font(14,FW_NORMAL);small=font(13,FW_SEMIBOLD);bold=font(15,FW_SEMIBOLD);clockFace=font(19,FW_BOLD,L"Consolas");pieceLabel=font(22,FW_BOLD);
 for(int i=0;i<36;i++)sprites[i]=(HBITMAP)LoadImageW(inst,MAKEINTRESOURCEW(101+i),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wc.lpszClassName=L"PocketChessWindow";RegisterClassW(&wc);
 RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);int w=std::min(900,int(work.right-work.left)),ht=std::min(737,int(work.bottom-work.top));
 win=CreateWindowW(L"PocketChessWindow",L"Pocket Chess",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,work.left+(work.right-work.left-w)/2,work.top+(work.bottom-work.top-ht)/2,w,ht,nullptr,nullptr,inst,nullptr);if(!win)return 1;
 styleFrame(win);ShowWindow(win,cmd);UpdateWindow(win);SetTimer(win,1,100,nullptr);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 downloadCancel=true;if(installer.joinable())installer.join();
 for(auto x:sprites)if(x)DeleteObject(x);for(auto f:{title,body,small,bold,clockFace,pieceLabel})DeleteObject(f);return 0;
}
