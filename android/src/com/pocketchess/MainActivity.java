package com.pocketchess;

import android.app.*;
import android.content.*;
import android.graphics.*;
import android.media.AudioManager;
import android.media.ToneGenerator;
import android.net.Uri;
import android.os.*;
import android.text.InputType;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.Locale;

public final class MainActivity extends Activity {
 static { System.loadLibrary("pocket"); }
 static native int tick(); static native int[] state(); static native int select(int s); static native int promote(int i);
 static native void action(int a,int v); static native boolean load(String p,boolean fen); static native String reportText(int t);
 static native void beginDrag(int s);static native int drop(int s);static native String[] moveData();
 int INK,SUB,ACCENT,BG,PAPER,LINE,CHOSEN,INVERSE;
 boolean darkMode;
 SharedPreferences preferences;
 static final int ROLE_INK=0,ROLE_ACCENT=1,ROLE_SUB=2;
 static final int PIECE_INK=0xff1d2927;
 void palette(){INK=darkMode?0xfff0efde:0xff1d2927;SUB=darkMode?0xffb0c1bd:0xff536660;ACCENT=darkMode?0xff8ad9b9:0xff185a49;BG=darkMode?0xff151c20:0xfff4f1eb;PAPER=darkMode?0xff222e32:0xfffffcf5;LINE=darkMode?0xff3a4b4d:0xffd9ded3;CHOSEN=darkMode?0xff354f4e:0xffe5eee2;INVERSE=darkMode?0xff172521:0xfffffdf7;}

 static final int[] L={0xffeee0be,0xffe0e8e1,0xffe5dae6,0xfff0d0a2,0xffc8e5e6,0xffa8bad3,0xfff9e1c7,0xffe5e5df},D={0xff7a9977,0xff7e96ad,0xff8f7c96,0xffa97151,0xff43848b,0xff526a91,0xffb77667,0xff777d7d};
 static final String[] COLORS={"Sage","Slate","Plum","Walnut","Ocean","Midnight","Terracotta","Graphite"};
 static final String[] SETS={"Chessnut","Carved","Geometric","Letter tokens"};
 static final String[] MODES={"VS ENGINE  /  YOU ARE WHITE","VS ENGINE  /  YOU ARE BLACK","LOCAL  /  TWO PLAYERS","STUDY  /  ANALYSIS"};
 static final String[] LEVELS={"1  Beginner","2  Casual","3  Club","4  Strong","5  Expert","6  Maximum"};
 static final String[] CLOCKS={"No clock","1 minute","3 minutes","5 minutes","10 minutes","15 min + 10 sec"};
 static final Typeface MEDIUM=Typeface.create("sans-serif-medium",Typeface.NORMAL);
 int[] st; final Bitmap[] sprites=new Bitmap[36]; Board board; TextView mode,status,eval,white,black,historyEmpty;
 ScrollView scroll;LinearLayout root,card;HistoryAdapter adapter;HistoryList history;PopupWindow look;Button exitHistory;
 int listTotal=-1,listGrades=-1,listCursor=-2,listReview=-1,listStart=1,listNumber=1;String[] moveRows=new String[0];
 Button undo,hint,claim,reviewButton,prev,next; LinearLayout playControls,reviewControls;
 final Handler timer=new Handler(); ToneGenerator tone; boolean running;
 final Runnable step=new Runnable(){public void run(){if(!running)return;int v=tick();if((v&1)!=0) beep();refresh();timer.postDelayed(this,(v&2)!=0?125:280);}};
 int dp(float n){return Math.round(n*getResources().getDisplayMetrics().density);}
 @Override public void onCreate(Bundle b){super.onCreate(b);
  preferences=getSharedPreferences("appearance",MODE_PRIVATE);darkMode=preferences.getBoolean("dark",false);palette();
  action(4,preferences.getInt("board",0));action(5,preferences.getInt("pieces",0));action(8,preferences.getBoolean("sound",true)?1:0);action(9,preferences.getBoolean("markers",true)?1:0);
  setVolumeControlStream(AudioManager.STREAM_MUSIC);try{tone=new ToneGenerator(AudioManager.STREAM_MUSIC,36);}catch(RuntimeException ignored){}
  for(int i=0;i<36;i++){String n=(i<12?"":i<24?"c":"g")+(i%12<6?"w":"b")+"PNBRQK".charAt(i%6);try(InputStream input=getAssets().open("pieces/"+n+".png")){sprites[i]=BitmapFactory.decodeStream(input);}catch(IOException ignored){}}
  scroll=new ScrollView(this);scroll.setBackgroundColor(BG);scroll.setFillViewport(true);
  LinearLayout outer=new LinearLayout(this);outer.setGravity(Gravity.CENTER_HORIZONTAL);outer.setPadding(dp(12),dp(9),dp(12),dp(16));outer.setOrientation(LinearLayout.VERTICAL);scroll.addView(outer);
  root=column();outer.addView(root,new LinearLayout.LayoutParams(-1,-2));
  outer.addOnLayoutChangeListener((v,l,t,r,bottom,ol,ot,or,ob)->{int width=Math.min(dp(560),r-l-dp(24));if(width>0 && root.getLayoutParams().width!=width){root.getLayoutParams().width=width;root.requestLayout();}});
  add(root,label("Pocket Chess",27,INK,true));
  mode=label("",11,ACCENT,true); mode.setPadding(0,dp(9),0,0);add(root,mode);
  status=label("",17,INK,true);add(root,status);
  black=label("BLACK",11,INK,true);black.setPadding(dp(12),dp(6),0,0);add(root,black);
  board=new Board();add(root,board);
  white=label("WHITE",11,INK,true);white.setPadding(dp(12),dp(3),0,dp(2));add(root,white);
  playControls=column();add(root,playControls);
  LinearLayout row=row(playControls);button(row,"New game",true,()->dialog("New game",new String[]{"Play engine as White","Play engine as Black","Two players on this device","Analysis board"},-1,i->command(0,i)));
  undo=button(row,"Undo",false,()->command(1,0)); hint=button(row,"Hint",false,()->command(2,0));
  row=row(playControls);button(row,"Flip",false,()->command(3,0));button(row,"Appearance",false,this::appearance);button(row,"PGN / FEN",false,this::files);
  row=row(playControls);reviewButton=button(row,"Review game",false,()->command(10,0));button(row,"Settings",false,this::settings);claim=button(row,"Claim draw",false,()->command(13,0));
  reviewControls=row(root);prev=button(reviewControls,"Previous",false,()->command(11,-1));next=button(reviewControls,"Next",false,()->command(11,1));exitHistory=button(reviewControls,"Live",false,()->command(12,0));
  card=column();card.setBackgroundColor(PAPER);card.setPadding(dp(10),dp(8),dp(10),dp(12));LinearLayout.LayoutParams cp=new LinearLayout.LayoutParams(-1,-2);cp.topMargin=dp(7);root.addView(card,cp);
  add(card,label("EVALUATION",11,ACCENT,true)); eval=label("",14,INK,false);add(card,eval);
  TextView moves=label("MOVE HISTORY",11,ACCENT,true);moves.setPadding(0,dp(10),0,0);add(card,moves);
  LinearLayout head=row(card);TextView number=label("#",12,SUB,true);head.addView(number,new LinearLayout.LayoutParams(dp(34),dp(26)));
  for(String name:new String[]{"WHITE","BLACK"}){TextView side=label(name,11,SUB,true);side.setPadding(dp(6),0,0,0);head.addView(side,new LinearLayout.LayoutParams(0,dp(26),1));}
  historyEmpty=label("Played moves appear here.",13,SUB,false);add(card,historyEmpty);
  history=new HistoryList();history.setDivider(null);history.setVerticalScrollBarEnabled(true);history.setCacheColorHint(Color.TRANSPARENT);adapter=new HistoryAdapter();history.setAdapter(adapter);
  card.addView(history,new LinearLayout.LayoutParams(-1,dp(174)));
  setContentView(scroll);restyle();refresh();
 }
 @Override protected void onResume(){super.onResume();running=true;timer.removeCallbacks(step);timer.post(step);}
 @Override protected void onPause(){super.onPause();running=false;timer.removeCallbacks(step);}
 @Override protected void onDestroy(){if(tone!=null){tone.release();tone=null;}super.onDestroy();}
 void beep(){if(tone!=null && st!=null && st[80]!=0)tone.startTone(ToneGenerator.TONE_PROP_BEEP,45);}
 LinearLayout column(){LinearLayout r=new LinearLayout(this);r.setOrientation(LinearLayout.VERTICAL);return r;}
 void add(LinearLayout to,View v){to.addView(v,new LinearLayout.LayoutParams(-1,-2));}
 LinearLayout row(LinearLayout to){LinearLayout r=new LinearLayout(this);to.addView(r,new LinearLayout.LayoutParams(-1,-2));return r;}
 TextView label(String msg,int sz,int color,boolean bold){TextView v=new TextView(this);v.setText(msg);v.setTextSize(sz);v.setTextColor(color);v.setTag(Integer.valueOf(color==ACCENT?ROLE_ACCENT:color==SUB?ROLE_SUB:ROLE_INK));if(bold)v.setTypeface(MEDIUM);return v;}
 Button button(LinearLayout row,String text,boolean primary,Runnable job){Button b=new Button(this);b.setText(text);b.setAllCaps(false);b.setTypeface(MEDIUM);b.setTextSize(13);b.setPadding(dp(3),0,dp(3),0);b.setMinWidth(0);b.setMinimumWidth(0);b.setSoundEffectsEnabled(false);
  b.setTag(Boolean.valueOf(primary));buttonPaint(b,primary);
  LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,dp(44),1);lp.setMargins(dp(2),dp(3),dp(2),0);row.addView(b,lp);b.setOnClickListener(v->job.run());return b;
 }
 android.graphics.drawable.GradientDrawable shape(int fill,int border,int width){android.graphics.drawable.GradientDrawable d=new android.graphics.drawable.GradientDrawable();d.setColor(fill);d.setStroke(dp(width),border);d.setCornerRadius(dp(7));return d;}
 void buttonPaint(Button b,boolean primary){b.setTextColor(primary?INVERSE:INK);b.setBackground(new android.graphics.drawable.RippleDrawable(android.content.res.ColorStateList.valueOf(0x33305f4a),shape(primary?ACCENT:PAPER,primary?ACCENT:LINE,1),null));}
 void recolor(View v){if(v instanceof Button && v.getTag() instanceof Boolean)buttonPaint((Button)v,(Boolean)v.getTag());else if(v instanceof TextView && v.getTag() instanceof Integer){int r=(Integer)v.getTag();((TextView)v).setTextColor(r==ROLE_ACCENT?ACCENT:r==ROLE_SUB?SUB:INK);}
  if(v instanceof ViewGroup && v!=history){ViewGroup g=(ViewGroup)v;for(int i=0;i<g.getChildCount();i++)recolor(g.getChildAt(i));}}
 void restyle(){getWindow().setStatusBarColor(darkMode?0xff18282a:ACCENT);getWindow().setNavigationBarColor(0xff172322);scroll.setBackgroundColor(BG);card.setBackground(shape(PAPER,LINE,1));recolor(root);adapter.notifyDataSetChanged();board.invalidate();}
 Context dialogContext(){return new ContextThemeWrapper(this,darkMode?android.R.style.Theme_Material_Dialog_Alert:android.R.style.Theme_Material_Light_Dialog_Alert);}
 interface Pick {void run(int i);}
 void dialog(String title,String[] choices,int checked,Pick pick){AlertDialog.Builder b=new AlertDialog.Builder(dialogContext()).setTitle(title);if(checked<0)b.setItems(choices,(d,i)->pick.run(i));else b.setSingleChoiceItems(choices,checked,(d,i)->{d.dismiss();pick.run(i);});b.setNegativeButton("Cancel",null).show();}
 void command(int n,int v){action(n,v);if(n==0||n==1)listTotal=-1;refresh();}
 void saveLook(){preferences.edit().putBoolean("dark",darkMode).putInt("board",st[65]).putInt("pieces",st[66]).putBoolean("sound",st[80]!=0).putBoolean("markers",st[67]!=0).apply();}
 void settings(){dialog("Settings",new String[]{"Built-in engine strength","Time control","Move sound: "+(st[80]!=0?"On":"Off"),"Legal markers: "+(st[67]!=0?"On":"Off"),"About"},-1,i->{
  switch(i){case 0:dialog("Built-in engine strength",LEVELS,st[82],j->command(6,j));break;
  case 1:dialog("Time control (restarts clocks)",CLOCKS,st[83],j->command(7,j));break;
  case 2:command(8,st[80]==0?1:0);saveLook();break;case 3:command(9,st[67]==0?1:0);saveLook();break;
  case 4:new AlertDialog.Builder(dialogContext()).setTitle("Pocket Chess 1.1").setMessage("Fully offline. Android uses the built-in engine. External engine downloads are on Windows. White-positive evaluation.\n\nChessnut art: Alexis Luengas, Apache 2.0.").setPositiveButton("OK",null).show();break;}
 });}
 void files(){dialog("Game files",new String[]{"Open PGN file","Paste PGN","Save PGN file","Copy PGN","Load FEN","Copy FEN"},-1,i->{
  if(i==0 || i==2){Intent it=new Intent(i==0?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);it.addCategory(Intent.CATEGORY_OPENABLE);it.setType(i==0?"*/*":"application/x-chess-pgn");
   if(i==2)it.putExtra(Intent.EXTRA_TITLE,"game.pgn");try{startActivityForResult(it,i==0?1:2);}catch(ActivityNotFoundException e){toast("No file picker. Use Paste PGN or Copy PGN instead.");}}
  else if(i==1 || i==4){boolean fen=i==4;EditText edit=new EditText(dialogContext());edit.setInputType(InputType.TYPE_CLASS_TEXT|(fen?0:InputType.TYPE_TEXT_FLAG_MULTI_LINE));if(fen)edit.setText(reportText(0));
   AlertDialog d=new AlertDialog.Builder(dialogContext()).setTitle(fen?"Load FEN":"Paste PGN").setView(edit).setNegativeButton("Cancel",null).setPositiveButton("Load",null).create();d.setOnShowListener(q->d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{if(load(edit.getText().toString(),fen)){listTotal=-1;refresh();d.dismiss();}else edit.setError(fen?"Invalid FEN. Check the six fields.":"Invalid standard PGN main line.");}));d.show();}
  else {String name=i==3?"PGN":"FEN";((ClipboardManager)getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText(name,reportText(i==3?1:0)));toast(name+" copied");}
 });}
 @Override protected void onActivityResult(int request,int result,Intent data){super.onActivityResult(request,result,data);if(result!=RESULT_OK || data==null || data.getData()==null)return;Uri u=data.getData();
  try{if(request==1){try(InputStream in=getContentResolver().openInputStream(u);ByteArrayOutputStream out=new ByteArrayOutputStream()){if(in==null)throw new IOException();byte[] b=new byte[4096];int n;while((n=in.read(b))!=-1){if(out.size()+n>262144)throw new IOException();out.write(b,0,n);}if(!load(new String(out.toByteArray(),StandardCharsets.UTF_8),false))throw new IOException();}listTotal=-1;toast("PGN loaded");}
   else if(request==2){try(OutputStream out=getContentResolver().openOutputStream(u,"wt")){if(out==null)throw new IOException();out.write(reportText(1).getBytes(StandardCharsets.UTF_8));}toast("PGN saved");}
  }catch(IOException|SecurityException e){toast(request==1?"Could not read a standard PGN main line (max 256 KB).":"Could not save PGN.");}refresh();
 }
 void toast(String t){Toast.makeText(this,t,Toast.LENGTH_SHORT).show();}
 static void put(TextView v,String s){if(!v.getText().toString().equals(s))v.setText(s);}
 static void enable(Button b,boolean on){b.setEnabled(on);b.setAlpha(on?1f:.55f);}
 String time(int t){return String.format(Locale.US,"%d:%02d",t/60,t%60);}
 void refresh(){int[] nextState=state();if(nextState==null)return;
  boolean changed=!java.util.Arrays.equals(st,nextState);st=nextState;boolean rev=st[84]>=0;
  put(mode,rev?(st[91]!=0?"GAME REVIEW":"MOVE HISTORY"):MODES[st[81]]);put(status,reportText(2));put(eval,reportText(3));
  put(black,st[64]!=0?"WHITE"+(st[79]!=0?"   "+time(st[77]):""):"BLACK"+(st[79]!=0?"   "+time(st[78]):""));
  put(white,st[64]!=0?"BLACK"+(st[79]!=0?"   "+time(st[78]):""):"WHITE"+(st[79]!=0?"   "+time(st[77]):""));
  playControls.setVisibility(rev?View.GONE:View.VISIBLE);reviewControls.setVisibility(rev?View.VISIBLE:View.GONE);put(exitHistory,st[91]!=0?"Back":"Live");
  enable(undo,st[85]>0);enable(hint,st[89]==0);enable(reviewButton,st[85]>0);claim.setVisibility(st[87]!=0?View.VISIBLE:View.GONE);put(claim,st[90]!=0?"Cancel claim":"Claim draw");
  enable(prev,st[84]>0);enable(next,rev&&st[84]<st[85]);if(changed)board.invalidate();
  if(listTotal!=st[85] || listGrades!=st[92] || listReview!=st[91] || listCursor!=st[84] || listStart!=st[93] || listNumber!=st[95]){
   boolean fresh=listTotal!=st[85] || listReview!=st[91] || listGrades!=st[92];boolean jump=listCursor!=st[84] || listTotal!=st[85] || listReview!=st[91];
   if(fresh)moveRows=moveData();listTotal=st[85];listGrades=st[92];listReview=st[91];listStart=st[93];listNumber=st[95];listCursor=st[84];
   historyEmpty.setVisibility(listTotal==0?View.VISIBLE:View.GONE);history.setVisibility(listTotal==0?View.GONE:View.VISIBLE);adapter.notifyDataSetChanged();
   if(jump && listTotal>0){int target=(Math.max(0,(listCursor<0?listTotal:listCursor)-1)+(listStart<0?1:0))/2;if(target<history.getFirstVisiblePosition() || target>=history.getLastVisiblePosition() || listCursor<0)history.setSelection(Math.max(0,target-2));}
  }
 }
 void appearance(){
  if(look!=null && look.isShowing())return;
  int width=Math.min(dp(480),getResources().getDisplayMetrics().widthPixels-dp(24));
  int height=Math.min(dp(620),getResources().getDisplayMetrics().heightPixels-dp(70));
  LinearLayout surface=column();surface.setPadding(dp(14),dp(12),dp(14),dp(12));surface.setBackground(shape(BG,LINE,1));
  ScrollView choices=new ScrollView(this);choices.setFillViewport(true);choices.setScrollbarFadingEnabled(false);LinearLayout grid=column();choices.addView(grid);
  add(surface,label("Appearance",23,INK,true));TextView subtitle=label("Preview and pick. Changes are saved.",13,SUB,false);add(surface,subtitle);
  LinearLayout toggle=row(surface);Button darkButton=button(toggle,darkMode?"Dark mode: on":"Dark mode: off",false,()->{
   darkMode=!darkMode;palette();saveLook();restyle();surface.setBackground(shape(BG,LINE,1));recolor(surface);((Button)toggle.getChildAt(0)).setText(darkMode?"Dark mode: on":"Dark mode: off");surface.invalidate();
   for(Preview v:tiles)v.invalidate();
  });
  surface.addView(choices,new LinearLayout.LayoutParams(-1,0,1));
  tiles.clear();section(grid,"PIECE SET");
  for(int k=0;k<2;k++){LinearLayout r=row(grid);for(int x=0;x<2;x++)tile(r,true,k*2+x);}
  section(grid,"BOARD COLORS");for(int k=0;k<4;k++){LinearLayout r=row(grid);for(int x=0;x<2;x++)tile(r,false,k*2+x);}
  button(row(surface),"Done",true,()->look.dismiss());
  look=new PopupWindow(surface,width,height,true);look.setBackgroundDrawable(shape(BG,LINE,1));look.setOutsideTouchable(true);look.setElevation(dp(10));
  look.setOnDismissListener(()->tiles.clear());look.showAtLocation(root,Gravity.CENTER,0,0);
 }
 java.util.ArrayList<Preview> tiles=new java.util.ArrayList<>();
 void section(LinearLayout wrap,String title){TextView v=label(title,11,ACCENT,true);v.setPadding(0,dp(14),0,dp(5));add(wrap,v);}
 void tile(LinearLayout row,boolean set,int i){Preview v=new Preview(set,i);tiles.add(v);LinearLayout.LayoutParams a=new LinearLayout.LayoutParams(0,dp(83),1);a.setMargins(dp(3),dp(3),dp(3),dp(3));row.addView(v,a);}
 final class Preview extends View {
  final boolean set;final int id;final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);final RectF dest=new RectF();
  Preview(boolean set,int id){super(MainActivity.this);this.set=set;this.id=id;setContentDescription(set?SETS[id]:COLORS[id]);setSoundEffectsEnabled(false);setFocusable(true);setOnClickListener(v->{command(set?5:4,id);saveLook();for(Preview t:tiles)t.invalidate();});}
  @Override protected void onDraw(Canvas c){int w=getWidth(),h=getHeight();boolean active=st[set?66:65]==id;p.setColor(active?CHOSEN:PAPER);c.drawRoundRect(1,1,w-1,h-1,dp(7),dp(7),p);p.setStyle(Paint.Style.STROKE);p.setColor(active?ACCENT:LINE);p.setStrokeWidth(dp(active?2:1));c.drawRoundRect(dp(2),dp(2),w-dp(2),h-dp(2),dp(6),dp(6),p);p.setStyle(Paint.Style.FILL);
   int n=set?2:4,sz=Math.min(dp(set?43:20),(w-dp(18))/n),x=(w-sz*n)/2,y=dp(7),theme=set?st[65]:id,look=set?id:st[66];
   for(int a=0;a<(set?1:2);a++)for(int b=0;b<n;b++){p.setColor((a+b)%2==0?D[theme]:L[theme]);c.drawRect(x+b*sz,y+a*sz,x+(b+1)*sz,y+(a+1)*sz,p);}
   if(set){drawPiece(c,p,dest,x,y,sz,6,look);drawPiece(c,p,dest,x+sz,y,sz,-2,look);}else{drawPiece(c,p,dest,x+sz,y,sz,-1,look);drawPiece(c,p,dest,x+2*sz,y+sz,sz,1,look);}
   p.setColor(active?ACCENT:INK);p.setTextSize(dp(12));p.setTypeface(MEDIUM);p.setTextAlign(Paint.Align.CENTER);c.drawText(set?SETS[id]:COLORS[id],w/2f,h-dp(12),p);
  }
 }
 final class HistoryList extends ListView {
  HistoryList(){super(MainActivity.this);setFocusable(false);setSelector(android.R.color.transparent);}
  @Override public boolean dispatchTouchEvent(MotionEvent e){int a=e.getActionMasked();if(a==MotionEvent.ACTION_DOWN && (canScrollVertically(-1)||canScrollVertically(1)))getParent().requestDisallowInterceptTouchEvent(true);
   boolean handled=super.dispatchTouchEvent(e);if(a==MotionEvent.ACTION_CANCEL || a==MotionEvent.ACTION_UP)getParent().requestDisallowInterceptTouchEvent(false);return handled;}
 }
 final class Cell extends LinearLayout {
  final TextView san,tag;int index=-1;
  Cell(){super(MainActivity.this);setOrientation(VERTICAL);setGravity(Gravity.CENTER_VERTICAL);setPadding(dp(7),dp(1),dp(4),dp(1));setSoundEffectsEnabled(false);
   san=label("",14,INK,true);san.setSingleLine();tag=label("",11,SUB,false);tag.setSingleLine();add(this,san);add(this,tag);setOnClickListener(v->{if(index>=0){command(14,index+1);scroll.smoothScrollTo(0,0);}});}
  void bind(int i,boolean active){index=i;boolean valid=i>=0 && 2*i+1<moveRows.length;setClickable(valid);setBackgroundColor(active?CHOSEN:Color.TRANSPARENT);san.setTextColor(active?ACCENT:INK);tag.setTextColor(active?ACCENT:SUB);
   String move=valid?moveRows[i*2]:"",grade=valid?moveRows[i*2+1]:"";put(san,move);put(tag,grade);tag.setVisibility(grade.isEmpty()?View.GONE:View.VISIBLE);
   setContentDescription(valid?move+(grade.isEmpty()?"":", "+grade)+(active?", current move":""):null);
  }
 }
 final class HistoryRow extends LinearLayout {
  final TextView number;final Cell whiteMove,blackMove;
  HistoryRow(){super(MainActivity.this);setOrientation(HORIZONTAL);setLayoutParams(new android.widget.AbsListView.LayoutParams(-1,dp(42)));
   number=label("",12,SUB,false);number.setGravity(Gravity.CENTER_VERTICAL);addView(number,new LinearLayout.LayoutParams(dp(34),-1));
   whiteMove=new Cell();addView(whiteMove,new LinearLayout.LayoutParams(0,-1,1));blackMove=new Cell();addView(blackMove,new LinearLayout.LayoutParams(0,-1,1));}
 }
 final class HistoryAdapter extends BaseAdapter {
  @Override public int getCount(){return listTotal<=0?0:(listTotal+(listStart<0?1:0)+1)/2;}
  @Override public Object getItem(int p){return p;}
  @Override public long getItemId(int p){return p;}
  @Override public View getView(int p,View convert,ViewGroup parent){HistoryRow r=convert instanceof HistoryRow?(HistoryRow)convert:new HistoryRow();r.setBackgroundColor(p%2==0?PAPER:BG);r.number.setTextColor(SUB);put(r.number,Integer.toString(listNumber+p));
   int i=p*2-(listStart<0?1:0),sel=(listCursor<0?listTotal:listCursor)-1;r.whiteMove.bind(i,i>=0&&i==sel);r.blackMove.bind(i+1,i+1==sel);return r;}
 }
 void drawPiece(Canvas c,Paint p,RectF dest,float x,float y,float size,int pc,int set){
  int a=Math.abs(pc);if(a==0)return;Bitmap image=set<3?sprites[12*set+(pc>0?0:6)+a-1]:null;
  if(image!=null){dest.set(x,y,x+size,y+size);p.setAlpha(255);c.drawBitmap(image,null,dest,p);}
  else{p.setColor(pc>0?0xfffcf4da:PIECE_INK);c.drawCircle(x+size/2,y+size/2,size*.34f,p);p.setColor(pc>0?PIECE_INK:0xfffcf4da);p.setTextAlign(Paint.Align.CENTER);p.setTypeface(MEDIUM);p.setTextSize(size*.45f);String glyph=" PNBRQK";c.drawText(glyph.substring(a,a+1),x+size/2,y+size/2-(p.ascent()+p.descent())/2,p);}
 }
 final class Board extends View {
  final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);final RectF dest=new RectF();int cell,left;
  int origin=-1,held=0,hidden=-1;boolean dragging,glide;
  float x,y,downX,downY,glideFromX,glideFromY,glideToX,glideToY;long glideStart,glideDuration;
  Board(){super(MainActivity.this);setContentDescription("Chessboard. Drag a piece or tap a piece and then its destination.");setSoundEffectsEnabled(false);setClickable(true);}
  @Override protected void onMeasure(int w,int h){int width=MeasureSpec.getSize(w);int edge=dp(12);int cap=Math.min(width-edge,getResources().getDisplayMetrics().heightPixels*7/10);cell=Math.max(1,cap/8);left=(width-8*cell+edge)/2;setMeasuredDimension(width,cell*8);}
  void rect(Canvas c,int x,int y,int w,int h,int col){p.setColor(col);c.drawRect(x,y,x+w,y+h,p);}
  int at(float xx,float yy){int x=(int)xx-left,y=(int)yy;if(x<0||y<0||x>=8*cell||y>=8*cell)return -1;int row=y/cell,col=x/cell;return st[64]!=0?row*8+7-col:(7-row)*8+col;}
  void finishGlide(int sq,boolean valid){if(sq<0){clearDrag();invalidate();return;}hidden=sq;dragging=false;glide=true;glideStart=SystemClock.uptimeMillis();glideDuration=valid?125:180;glideFromX=x;glideFromY=y;
   int col=st[64]!=0?7-sq%8:sq%8,row=st[64]!=0?sq/8:7-sq/8;glideToX=left+(col+.5f)*cell;glideToY=(row+.5f)*cell;postInvalidateOnAnimation();}
  void clearDrag(){dragging=false;glide=false;origin=-1;held=0;hidden=-1;}
  @Override protected void onDraw(Canvas c){if(st==null)return;
   if(glide){float t=Math.min(1f,(SystemClock.uptimeMillis()-glideStart)/(float)glideDuration),ease=1f-(1f-t)*(1f-t)*(1f-t);x=glideFromX+(glideToX-glideFromX)*ease;y=glideFromY+(glideToY-glideFromY)*ease;if(t>=1f)clearDrag();else postInvalidateOnAnimation();}
   int size=cell*8;rect(c,left-dp(9),0,dp(6),size,0xff182124);int share=(int)(size*(0.5+0.47*Math.tanh(st[76]/440.0)));
   rect(c,left-dp(8),st[64]!=0?1:size-share,dp(4),Math.max(1,share-1),0xfffdfae7);
   for(int row=0;row<8;row++)for(int f=0;f<8;f++){
    int sq=st[64]!=0?row*8+7-f:(7-row)*8+f,x=left+cell*f,y=cell*row;boolean dark=((f+row)&1)==1;
    int color=dark?D[st[65]]:L[st[65]];if(sq==st[69]||sq==st[70])color=dark?0xffa9ab51:0xffd8d68d;
    if(sq==st[71])color=0xffe27e6c;if(sq==st[68])color=0xff5eb592;if(sq==st[72]||sq==st[73])color=0xff76b9c5;rect(c,x,y,cell,cell,color);
    int pc=st[sq];if(sq!=hidden)drawPiece(c,p,dest,x,y,cell,pc,st[66]);
    if((dragging || st[67]!=0) && ((st[74+sq/32] >>> (sq%32))&1)!=0){p.setColor(0xff185a49);if(pc==0)c.drawCircle(x+cell/2f,y+cell/2f,cell*.095f,p);else{p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(dp(2));c.drawRect(x+dp(2),y+dp(2),x+cell-dp(2),y+cell-dp(2),p);p.setStyle(Paint.Style.FILL);}}
    p.setColor(PIECE_INK);p.setTypeface(MEDIUM);p.setTextSize(Math.max(dp(8),cell*.23f));
    if(f==0){p.setTextAlign(Paint.Align.LEFT);c.drawText(String.valueOf(1+sq/8),x+dp(2),y-p.ascent(),p);}
    if(row==7){p.setTextAlign(Paint.Align.RIGHT);c.drawText(String.valueOf((char)('a'+sq%8)),x+cell-dp(2),y+cell-dp(2),p);}
   }
   if((dragging || glide) && held!=0){float w=cell+(dragging?dp(7):dp(3));p.setColor(0x8820312a);c.drawOval(x-w*.35f,y+w*.21f,x+w*.35f,y+w*.48f,p);drawPiece(c,p,dest,x-w/2,y-w/2,w,held,st[66]);}
  }
  @Override public boolean onTouchEvent(MotionEvent e){if(st==null||st[84]>=0)return true;float mx=e.getX(),my=e.getY();int q=at(mx,my);int a=e.getActionMasked();
   if(a==MotionEvent.ACTION_DOWN){clearDrag();downX=x=mx;downY=y=my;
    if(q>=0 && st[89]==0 && st[q]*st[88]>0){origin=q;held=st[q];getParent().requestDisallowInterceptTouchEvent(true);}invalidate();return true;}
   if(a==MotionEvent.ACTION_MOVE && origin>=0){
    if(!dragging && Math.hypot(mx-downX,my-downY)>=ViewConfiguration.get(MainActivity.this).getScaledTouchSlop()){dragging=true;hidden=origin;beginDrag(origin);refresh();}
    if(dragging){x=mx;y=my-dp(8);invalidate();}return true;}
   if(a==MotionEvent.ACTION_CANCEL){int sq=origin;if(dragging)finishGlide(sq,false);else clearDrag();getParent().requestDisallowInterceptTouchEvent(false);invalidate();return true;}
   if(a==MotionEvent.ACTION_UP){getParent().requestDisallowInterceptTouchEvent(false);performClick();if(dragging){x=mx;y=my-dp(8);int from=origin,r=drop(q);refresh();
     if(r==2){finishGlide(from,false);promotion();}else if(r==1){held=st[q];beep();finishGlide(q,true);}else finishGlide(from,false);
    }else{clearDrag();if(q>=0){int r=select(q);if(r==1)beep();else if(r==2)promotion();}refresh();}return true;}
   return true;
  }
  void promotion(){dialog("Promote to",new String[]{"Queen","Rook","Bishop","Knight"},-1,i->{clearDrag();if(promote(i)==1)beep();refresh();});}
  @Override public boolean performClick(){super.performClick();return true;}
 }
}
