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
using namespace chess;
static Session game;static Review review;static int cursor=-1;static Game reviewed;
static HINSTANCE inst;static HWND win;
static HBITMAP sprites[12];static HFONT title,body,small,bold,clockFace,pieceLabel;
static std::shared_ptr<UciInfo> uinfo;static std::wstring fenBox;
static int bx,by,cell,panel,panelW,hover=0;
static bool claimIntent=false;
static const COLORREF bg=RGB(244,241,235),ink=RGB(29,41,39),sub=RGB(83,102,96),paper=RGB(255,252,245),accent=RGB(24,90,73),line=RGB(217,222,211);
static const COLORREF light[]={RGB(238,224,190),RGB(224,232,225),RGB(229,218,230)};
static const COLORREF dark[]={RGB(122,153,119),RGB(126,150,173),RGB(143,124,150)};
struct Button{RECT r;int id;std::wstring caption;bool enabled;};static std::vector<Button> buttons;
enum {NEW=1001,UNDO,HINT,FLIP,CLAIM,SETTINGS,OPEN,SAVE,FEN,ENGINE,ABOUT,NWHITE=1100,NBLACK,NLOCAL,NANALYSIS,BUILTIN=1120,EXTERNAL,IDENTITY,REVIEW,PREV,NEXT,BACK,THEME=1200,SET=1210,LEVEL=1220,CLOCK=1230,SOUND=1240,DOTS};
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
 COLORREF fill=!enabled?RGB(242,241,234):primary?(hover==id?RGB(34,111,88):accent):(hover==id?RGB(227,239,226):RGB(249,248,240));
 rect(h,x,y,w,ht,fill);if(!primary)outline(h,x,y,w,ht,1,line);text(h,label,x+4,y,w-8,ht,bold,enabled?(primary?RGB(255,253,247):ink):RGB(113,130,121),DT_CENTER);
}
static void draw(HDC h,int w,int ht){
 buttons.clear();rect(h,0,0,w,ht,bg);
 const int margin=22,gap=24;panelW=std::max(244,std::min(350,w*35/100));
 cell=std::max(32,std::min((w-2*margin-gap-panelW-21)/8,(ht-150)/8));int span=cell*8;
 bx=margin+18;by=101;panel=bx+span+gap;
 text(h,L"POCKET CHESS",margin,15,360,45,title);
 text(h,L"OFFLINE  /  PLAY & STUDY",margin+2,56,355,15,small,accent);
 text(h,L"V1.0",w-margin-60,23,60,28,bold,sub,DT_RIGHT);
 auto rs=cursor<0?Review::Snapshot{}:review.snapshot();
 const auto& p=cursor<0?game.game.pos():reviewed.positions[cursor];Move last=cursor<0?(game.game.played.empty()?Move{}:game.game.played.back()):(cursor?reviewed.played[cursor-1]:Move{});
 int check=p.check()?p.king[p.side<0]:-1;int barX=bx-15;int eval=cursor>=0?(cursor && cursor<=int(rs.moves.size())?rs.moves[cursor-1].cp:0):game.report.cp;double share=0.5+0.47*std::tanh(eval/440.0);int white=std::clamp(int(span*share),2,span-2);
 rect(h,barX,by,9,span,ink);rect(h,barX+1,game.flip?by+1:by+span-white,7,white-1,RGB(253,250,231));
 outline(h,bx-1,by-1,span+2,span+2,1,ink);
 HDC image=CreateCompatibleDC(h);
 for(int v=0;v<64;v++){
  int row=v/8,col=v%8;int sq=game.flip?row*8+7-col:(7-row)*8+col,x=bx+cell*col,y=by+cell*row;bool dusky=(row+col)%2;
  COLORREF fill=dusky?dark[game.theme]:light[game.theme];
  if(sq==last.from || sq==last.to)fill=dusky?RGB(169,171,81):RGB(216,214,141);
  if(sq==check)fill=RGB(226,126,108);
  if(cursor<0 && sq==game.selected)fill=RGB(94,181,146);
  if(cursor<0 && game.hint && (sq==game.hint.from||sq==game.hint.to))fill=RGB(118,185,197);
  rect(h,x,y,cell,cell,fill);
  int pc=p.board[sq];if(pc){int k=(pc>0?0:6)+abs(pc)-1;
   if(game.set==0 && sprites[k]){auto old=SelectObject(image,sprites[k]);AlphaBlend(h,x,y,cell,cell,image,0,0,96,96,BLENDFUNCTION{AC_SRC_OVER,0,255,AC_SRC_ALPHA});SelectObject(image,old);}
   else {int d=cell*67/100;circle(h,x+(cell-d)/2,y+(cell-d)/2,d,pc>0?RGB(252,244,218):ink);text(h,std::wstring(1,L" PNBRQK"[abs(pc)]),x,y,cell,cell,pieceLabel,pc>0?ink:RGB(252,244,218),DT_CENTER);}
  }
  bool target=false;for(auto m:game.options)if(m.to==sq){target=true;break;}
  if(cursor<0 && game.dots && target){if(pc)outline(h,x+2,y+2,cell-4,cell-4,3,accent);else{int d=std::max(8,cell/5);circle(h,x+(cell-d)/2,y+(cell-d)/2,d,accent);}}
  if(col==0)text(h,std::wstring(1,L'1'+sq/8),x+3,y+1,20,15,small,ink);
  if(row==7)text(h,std::wstring(1,L'a'+sq%8),x+cell-16,y+cell-16,13,14,small,ink,DT_RIGHT);
 }
 DeleteDC(image);
 bool hasClock=cursor<0 && game.enabledClock();int lower=by+span+9;
 text(h,game.flip?L"BLACK":L"WHITE",bx,lower,100,25,bold,ink);
 if(hasClock)text(h,clockText(game.getTime(game.flip?-1:1)),bx+span-110,lower,110,25,clockFace,ink,DT_RIGHT);
 text(h,game.flip?L"WHITE":L"BLACK",bx,by-25,100,20,bold,ink);
 if(hasClock)text(h,clockText(game.getTime(game.flip?1:-1)),bx+span-110,by-25,110,20,clockFace,ink,DT_RIGHT);
 int y=by,x=panel,pw=std::min(panelW,w-panel-margin);rect(h,x-10,y-1,pw+20,ht-y-16,paper);
 if(cursor>=0){
  text(h,L"STUDY  /  GAME REVIEW",x,y,pw,20,small,accent);y+=25;
  text(h,L"Move "+std::to_wstring(cursor)+L" of "+std::to_wstring(reviewed.played.size()),x,y,pw,27,bold);y+=32;
  int b=(pw-12)/3;btn(h,PREV,L"Previous",x,y,b,34,cursor>0);btn(h,NEXT,L"Next",x+b+6,y,b,34,cursor<int(reviewed.played.size()));btn(h,BACK,L"Back",x+2*(b+6),y,pw-2*(b+6));y+=42;
  text(h,wstr("White "+Review::accuracy(rs.moves,reviewed,1)+"   /   Black "+Review::accuracy(rs.moves,reviewed,-1)),x,y,pw,23,bold);y+=26;
  std::wstring progress=rs.complete?L"Review finished":L"Reviewing "+std::to_wstring(rs.moves.size())+L" / "+std::to_wstring(reviewed.played.size());
  text(h,progress,x,y,pw,20,small,sub);y+=23;
  text(h,L"Engine estimates, not Chess.com's formula.",x,y,pw,31,small,sub,DT_LEFT,true);y+=31;
  if(!rs.issue.empty()){text(h,wstr(rs.issue),x,y,pw,35,small,RGB(134,61,36),DT_LEFT,true);y+=35;}
  if(cursor && cursor<=int(rs.moves.size())){auto a=rs.moves[cursor-1];std::wstring score=a.mate?(a.cp>0?L"White has mate":L"Black has mate"):std::to_wstring(a.cp)+L" cp";text(h,wstr(a.san+a.glyph+"  /  "+a.label)+L"  /  "+score,x,y,pw,25,bold,accent);y+=30;}
  rect(h,x,y,pw,1,line);y+=8;int rows=std::max(0,(ht-y-18)/22),total=reviewed.played.size();int first=std::min(std::max(0,cursor-rows/2-1),std::max(0,total-rows));
  for(int i=first;i<std::min(total,first+rows);i++,y+=22){
   if(i+1==cursor)rect(h,x,y,pw,21,RGB(225,239,222));auto& a=reviewed.positions[i];std::string t=std::to_string(a.full)+(a.side>0?". ":"... ")+reviewed.notation[i];
   if(i<int(rs.moves.size())){auto& g=rs.moves[i];t+=g.glyph+"    "+g.label;}
   text(h,wstr(t),x+4,y,pw-8,21,body);
  }
  return;
 }
 const wchar_t* modes[]={L"VS ENGINE  /  YOU ARE WHITE",L"VS ENGINE  /  YOU ARE BLACK",L"LOCAL  /  TWO PLAYERS",L"STUDY  /  ANALYSIS"};
 text(h,modes[game.mode],x,y,pw,19,small,accent);y+=21;
 text(h,wstr(game.status()),x,y,pw,28,bold);y+=31;
 int b=(pw-6)/2;
 btn(h,NEW,L"New game",x,y,b);btn(h,ENGINE,L"Engine",x+b+6,y,pw-b-6);y+=39;
 btn(h,UNDO,L"Undo",x,y,b,33,!game.game.played.empty());btn(h,HINT,L"Hint / analyze",x+b+6,y,pw-b-6,33,game.end.empty() && !game.aiTurn());y+=39;
 btn(h,FLIP,L"Flip board",x,y,b);btn(h,SETTINGS,L"Settings",x+b+6,y,pw-b-6);y+=39;
 btn(h,OPEN,L"Open PGN",x,y,b);btn(h,SAVE,L"Save PGN",x+b+6,y,pw-b-6);y+=39;
 btn(h,FEN,L"Load FEN",x,y,b);btn(h,CLAIM,claimIntent?L"Cancel claim":L"Claim draw",x+b+6,y,pw-b-6,33,game.canClaim() || claimIntent);y+=39;
 btn(h,REVIEW,L"Review game",x,y,pw,33,!game.game.played.empty());y+=39;
 if(ht-y<115)return;
 rect(h,x,y+4,pw,1,line);y+=11;
 std::wstring score=L"No evaluation yet";
 if(game.busy())score=L"Engine thinking...";
 else if(game.report.move){if(game.report.mate)score=game.report.cp>0?L"White has mate":L"Black has mate";
  else {wchar_t t[64];swprintf(t,64,L"%+.2f   /   depth %d",game.report.cp/100.0,game.report.depth);score=t;}}
 text(h,L"EVALUATION",x,y,pw,17,small,accent);y+=17;text(h,score,x,y,pw,23,bold);y+=25;
 if(!game.note.empty()){text(h,wstr(game.note),x,y,pw,40,small,RGB(134,61,36),DT_LEFT,true);y+=39;}
 else if(game.usingExternal() && uinfo){std::string label;{std::lock_guard<std::mutex> lock(uinfo->lock);label=uinfo->name;}if(!label.empty()){text(h,wstr(label),x,y,pw,18,small,sub);y+=20;}}
 else if(!game.report.pv.empty()){text(h,wstr(game.report.pv),x,y,pw,19,small,sub);y+=22;}
 if(y+43>=ht)return;
 rect(h,x,y+3,pw,1,line);y+=10;text(h,L"MOVES",x,y,pw,17,small,accent);y+=20;
 int n=int(game.game.notation.size()),rows=std::max(0,(ht-19-y)/20);int first=std::max(0,n-rows*2);if(first && (first&1))first++;
 if(!n)text(h,L"Your moves will appear here.",x,y,pw,20,small,sub);
 for(int i=first;i<n && y<ht-16;){auto& a=game.game.positions[i];std::wstring row=std::to_wstring(a.full)+(a.side==1?L".   ":L"...   ")+wstr(game.game.notation[i++]);if(a.side>0 && i<n)row+=L"     "+wstr(game.game.notation[i++]);text(h,row,x,y,pw,20,body);y+=20;}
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
static void command(int id,int x=0,int y=0){
 if(id>=NWHITE && id<=NANALYSIS){claimIntent=false;game.reset(id-NWHITE);return;}
 if(id>=THEME && id<THEME+3){game.theme=id-THEME;return;}
 if(id>=SET && id<SET+2){game.set=id-SET;return;}
 if(id>=LEVEL && id<LEVEL+6){game.level=id-LEVEL;game.changedSearch();if(game.usingExternal()&&!game.aiTurn())game.analyze();return;}
 if(id>=CLOCK && id<CLOCK+6){game.clock=id-CLOCK;game.clockReset();game.note="Clock restarted from the selected time control.";return;}
 switch(id){
 case REVIEW:if(!game.game.played.empty()){reviewed=game.game;cursor=0;review.start(reviewed,game.usingExternal()?game.external:External{},game.level);}break;
 case PREV:if(cursor>0)cursor--;break;case NEXT:if(cursor>=0 && cursor<int(reviewed.played.size()))cursor++;break;case BACK:review.stop();cursor=-1;break;
 case NEW:{auto m=CreatePopupMenu();menu(m,NWHITE,L"Play engine as White",game.mode==0);menu(m,NBLACK,L"Play engine as Black",game.mode==1);menu(m,NLOCAL,L"Two players on this device",game.mode==2);menu(m,NANALYSIS,L"Analysis board",game.mode==3);popup(m,x,y);break;}
 case UNDO:game.undo();claimIntent=false;break;case HINT:game.analyze();break;case FLIP:game.flip=!game.flip;break;
 case CLAIM:if(claimIntent){claimIntent=false;game.note.clear();}else if(!game.claim() && game.canClaim()){claimIntent=true;game.note="Select the intended move to claim the draw.";}break;
 case SETTINGS:{auto m=CreatePopupMenu(),themes=CreatePopupMenu(),sets=CreatePopupMenu(),clocks=CreatePopupMenu();
  const wchar_t* t[]={L"Sage",L"Slate",L"Plum"};const wchar_t* c[]={L"No clock",L"1 minute",L"3 minutes",L"5 minutes",L"10 minutes",L"15 minutes + 10 seconds"};
  for(int i=0;i<3;i++)menu(themes,THEME+i,t[i],game.theme==i);for(int i=0;i<6;i++)menu(clocks,CLOCK+i,c[i],game.clock==i);
  menu(sets,SET,L"Chessnut",game.set==0);menu(sets,SET+1,L"Letter tokens",game.set==1);
  AppendMenuW(m,MF_POPUP,(UINT_PTR)themes,L"Board colors");AppendMenuW(m,MF_POPUP,(UINT_PTR)sets,L"Piece set");AppendMenuW(m,MF_POPUP,(UINT_PTR)clocks,L"Time control");menu(m,SOUND,L"Move sound",game.sound);menu(m,DOTS,L"Legal move markers",game.dots);menu(m,ABOUT,L"About");popup(m,x,y);break;}
 case SOUND:game.sound=!game.sound;break;case DOTS:game.dots=!game.dots;break;
 case ENGINE:{auto m=CreatePopupMenu(),levels=CreatePopupMenu();const wchar_t* l[]={L"1  Beginner",L"2  Casual",L"3  Club",L"4  Strong",L"5  Expert",L"6  Maximum"};for(int i=0;i<6;i++)menu(levels,LEVEL+i,l[i],game.level==i);
  menu(m,BUILTIN,L"Built-in engine",!game.usingExternal());menu(m,EXTERNAL,L"Browse for a UCI engine...",game.usingExternal());if(uinfo)menu(m,IDENTITY,L"External engine details");AppendMenuW(m,MF_POPUP,(UINT_PTR)levels,L"Strength level");popup(m,x,y);break;}
 case BUILTIN:game.setExternal(false);break;
 case EXTERNAL:{auto p=file(false,true);if(p.empty())break;
  if(MessageBoxW(win,L"This runs the selected program on your computer. Only choose a chess engine executable you trust. Run it now?",L"Use external UCI engine",MB_OKCANCEL|MB_ICONWARNING)!=IDOK)break;
  uinfo=std::make_shared<UciInfo>();game.external=uciEngine(p,uinfo);game.setExternal(true);if(!game.aiTurn()&&game.end.empty())game.analyze();break;}
 case IDENTITY:{if(!uinfo)break;std::wstring a;{std::lock_guard<std::mutex> lock(uinfo->lock);a=wstr(uinfo->name)+L"\n"+wstr(uinfo->author)+L"\n"+wstr(uinfo->strength);}if(a==L"\n\n")a=L"No engine identity received.";MessageBoxW(win,a.c_str(),L"External engine details",MB_OK);break;}
 case OPEN:{auto p=file(false,false);if(p.empty())break;std::ifstream in(std::filesystem::path(p),std::ios::binary);std::string s(262145,'\0');in.read(s.data(),s.size());s.resize(in.gcount());Game g;if(!Game::loadPGN(s,g))MessageBoxW(win,L"Could not read a standard PGN main line (limit 256 KB / 2,048 plies).",L"Can't open PGN",MB_OK|MB_ICONWARNING);else{game.install(std::move(g));claimIntent=false;game.note="PGN loaded. Undo to review earlier moves.";}break;}
 case SAVE:{auto p=file(true,false);if(p.empty())break;std::ofstream out(std::filesystem::path(p),std::ios::binary);out<<game.game.pgn(game.gameResult());out.close();if(!out)MessageBoxW(win,L"The file could not be saved.",L"Can't save PGN",MB_OK|MB_ICONWARNING);else game.note="PGN saved.";break;}
 case FEN:{fenBox=wstr(game.game.pos().fen());if(DialogBoxParamW(inst,MAKEINTRESOURCEW(200),win,FenDialog,0)==1){Game g;Pos::parse(utf8(fenBox),g.positions.front());game.install(std::move(g));claimIntent=false;}break;}
 case ABOUT:MessageBoxW(win,L"Pocket Chess 1.0\n\nFully offline. Standard chess. White-positive evaluation.\nChessnut art: Alexis Luengas, Apache 2.0.\n\nCtrl+N new game, Ctrl+Z undo, Ctrl+O open, Ctrl+S save.",L"About Pocket Chess",MB_OK);break;
 }
}
static void click(int x,int y){for(auto b:buttons)if(b.enabled && PtInRect(&b.r,POINT{x,y})){command(b.id,b.r.left,b.r.bottom);return;}
 if(cursor>=0)return;
 if(x<bx || y<by || x>=bx+8*cell || y>=by+8*cell)return;
 int r=(y-by)/cell,c=(x-bx)/cell,s=game.flip?r*8+7-c:(7-r)*8+c;auto m=game.choose(s);
 if(!m.n)return;Move chosen=m.v[0];
 if(m.n>1){auto menuHandle=CreatePopupMenu();for(int i=0;i<m.n;i++)menu(menuHandle,1+i, m.v[i].prom==Q?L"Queen":m.v[i].prom==R?L"Rook":m.v[i].prom==B?L"Bishop":L"Knight");POINT p{x,y};ClientToScreen(win,&p);int i=TrackPopupMenu(menuHandle,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,win,nullptr);DestroyMenu(menuHandle);if(!i)return;chosen=m.v[i-1];}
 if(claimIntent){if(game.claimMove(chosen))claimIntent=false;else game.note="That move would not allow a draw claim. Try another move or cancel.";}
 else if(game.play(chosen))sound();
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_GETMINMAXINFO:{auto p=(MINMAXINFO*)lp;p->ptMinTrackSize={665,603};return 0;}
 case WM_PAINT:{PAINTSTRUCT ps;HDC target=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);if(r.right>0&&r.bottom>0){HDC mem=CreateCompatibleDC(target);HBITMAP b=CreateCompatibleBitmap(target,r.right,r.bottom);auto old=SelectObject(mem,b);draw(mem,r.right,r.bottom);BitBlt(target,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(b);DeleteDC(mem);}EndPaint(h,&ps);return 0;}
 case WM_MOUSEMOVE:{int id=0;POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};for(auto b:buttons)if(b.enabled && PtInRect(&b.r,p))id=b.id;if(id!=hover){hover=id;InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_LBUTTONUP:click(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_COMMAND:command(LOWORD(wp));InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_KEYDOWN:if(cursor>=0){if(wp==VK_LEFT)command(PREV);if(wp==VK_RIGHT)command(NEXT);if(wp==VK_ESCAPE)command(BACK);InvalidateRect(h,nullptr,FALSE);return 0;}if(GetKeyState(VK_CONTROL)<0){if(wp=='N')command(NEW,panel,114);if(wp=='Z')command(UNDO);if(wp=='O')command(OPEN);if(wp=='S')command(SAVE);InvalidateRect(h,nullptr,FALSE);return 0;}break;
 case WM_TIMER:{bool was=game.busy();int prev=game.getTime(game.game.pos().side);auto old=game.end.empty();bool moved=game.tick();if(moved)sound();if(cursor>=0||was||game.busy()||moved||prev!=game.getTime(game.game.pos().side)||old!=game.end.empty())InvalidateRect(h,nullptr,FALSE);return 0;}
 case WM_DESTROY:KillTimer(h,1);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,wp,lp);
}
static HFONT font(int size,int weight,const wchar_t* face=L"Segoe UI"){return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int cmd){
 inst=h;SetProcessDPIAware();title=font(33,FW_BOLD);body=font(14,FW_NORMAL);small=font(13,FW_SEMIBOLD);bold=font(15,FW_SEMIBOLD);clockFace=font(19,FW_BOLD,L"Consolas");pieceLabel=font(22,FW_BOLD);
 for(int i=0;i<12;i++)sprites[i]=(HBITMAP)LoadImageW(inst,MAKEINTRESOURCEW(101+i),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=inst;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(nullptr,IDI_APPLICATION);wc.lpszClassName=L"PocketChessWindow";RegisterClassW(&wc);
 RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);int w=std::min(900,int(work.right-work.left)),ht=std::min(737,int(work.bottom-work.top));
 win=CreateWindowW(wc.lpszClassName,L"Pocket Chess",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,work.left+(work.right-work.left-w)/2,work.top+(work.bottom-work.top-ht)/2,w,ht,nullptr,nullptr,inst,nullptr);if(!win)return 1;
 ShowWindow(win,cmd);UpdateWindow(win);SetTimer(win,1,100,nullptr);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 for(auto x:sprites)if(x)DeleteObject(x);for(auto f:{title,body,small,bold,clockFace,pieceLabel})DeleteObject(f);return 0;
}
