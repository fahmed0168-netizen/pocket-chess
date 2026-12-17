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
 static final int INK=0xff1d2927,SUB=0xff536660,ACCENT=0xff185a49,BG=0xfff4f1eb,PAPER=0xfffffcf5,LINE=0xffd9ded3;
 static final int[] L={0xffeee0be,0xffe0e8e1,0xffe5daE6},D={0xff7a9977,0xff7e96ad,0xff8f7c96};
 static final String[] MODES={"VS ENGINE  /  YOU ARE WHITE","VS ENGINE  /  YOU ARE BLACK","LOCAL  /  TWO PLAYERS","STUDY  /  ANALYSIS"};
 static final String[] LEVELS={"1  Beginner","2  Casual","3  Club","4  Strong","5  Expert","6  Maximum"};
 static final String[] CLOCKS={"No clock","1 minute","3 minutes","5 minutes","10 minutes","15 min + 10 sec"};
 static final Typeface MEDIUM=Typeface.create("sans-serif-medium",Typeface.NORMAL);
 int[] st; final Bitmap[] sprites=new Bitmap[12]; Board board; TextView mode,status,eval,history,white,black;
 Button undo,hint,claim,reviewButton,prev,next; LinearLayout playControls,reviewControls;
 final Handler timer=new Handler(); ToneGenerator tone; boolean running;
 final Runnable step=new Runnable(){public void run(){if(!running)return;int v=tick();if((v&1)!=0) beep();refresh();timer.postDelayed(this,(v&2)!=0?125:280);}};
 int dp(float n){return Math.round(n*getResources().getDisplayMetrics().density);}
 @Override public void onCreate(Bundle b){super.onCreate(b);getWindow().setStatusBarColor(ACCENT);getWindow().setNavigationBarColor(INK);
  setVolumeControlStream(AudioManager.STREAM_MUSIC);try{tone=new ToneGenerator(AudioManager.STREAM_MUSIC,36);}catch(RuntimeException ignored){}
  for(int i=0;i<12;i++){String n=(i<6?"w":"b")+"PNBRQK".charAt(i%6);try(InputStream input=getAssets().open("pieces/"+n+".png")){sprites[i]=BitmapFactory.decodeStream(input);}catch(IOException ignored){}}
  ScrollView scroll=new ScrollView(this);scroll.setBackgroundColor(BG);scroll.setFillViewport(true);
  LinearLayout outer=new LinearLayout(this);outer.setGravity(Gravity.CENTER_HORIZONTAL);outer.setPadding(dp(12),dp(9),dp(12),dp(16));outer.setOrientation(LinearLayout.VERTICAL);scroll.addView(outer);
  LinearLayout root=column();outer.addView(root,new LinearLayout.LayoutParams(-1,-2));
  outer.addOnLayoutChangeListener((v,l,t,r,bottom,ol,ot,or,ob)->{int width=Math.min(dp(560),r-l-dp(24));if(width>0 && root.getLayoutParams().width!=width){root.getLayoutParams().width=width;root.requestLayout();}});
  add(root,label("POCKET CHESS",27,INK,true)); add(root,label("OFFLINE  /  PLAY & STUDY",11,ACCENT,true));
  mode=label("",11,ACCENT,true); mode.setPadding(0,dp(9),0,0);add(root,mode);
  status=label("",17,INK,true);add(root,status);
  black=label("BLACK",11,INK,true);black.setPadding(dp(12),dp(6),0,0);add(root,black);
  board=new Board();add(root,board);
  white=label("WHITE",11,INK,true);white.setPadding(dp(12),dp(3),0,dp(2));add(root,white);
  playControls=column();add(root,playControls);
  LinearLayout row=row(playControls);button(row,"New game",true,()->dialog("New game",new String[]{"Play engine as White","Play engine as Black","Two players on this device","Analysis board"},-1,i->command(0,i)));
  undo=button(row,"Undo",false,()->command(1,0)); hint=button(row,"Hint",false,()->command(2,0));
  row=row(playControls);button(row,"Flip",false,()->command(3,0));button(row,"Settings",false,this::settings);button(row,"PGN / FEN",false,this::files);
  row=row(playControls);reviewButton=button(row,"Review game",false,()->command(10,0));claim=button(row,"Claim draw",false,()->command(13,0));
  reviewControls=row(root);prev=button(reviewControls,"Previous",false,()->command(11,-1));next=button(reviewControls,"Next",false,()->command(11,1));button(reviewControls,"Back",false,()->command(12,0));
  LinearLayout card=column();card.setBackgroundColor(PAPER);card.setPadding(dp(10),dp(8),dp(10),dp(12));LinearLayout.LayoutParams cp=new LinearLayout.LayoutParams(-1,-2);cp.topMargin=dp(7);root.addView(card,cp);
  add(card,label("EVALUATION",11,ACCENT,true)); eval=label("",14,INK,false);add(card,eval);
  TextView moves=label("MOVES",11,ACCENT,true);moves.setPadding(0,dp(10),0,0);add(card,moves);history=label("",14,SUB,false);add(card,history);
  setContentView(scroll);refresh();
 }
 @Override protected void onResume(){super.onResume();running=true;timer.removeCallbacks(step);timer.post(step);}
 @Override protected void onPause(){super.onPause();running=false;timer.removeCallbacks(step);}
 @Override protected void onDestroy(){if(tone!=null){tone.release();tone=null;}super.onDestroy();}
 void beep(){if(tone!=null && st!=null && st[80]!=0)tone.startTone(ToneGenerator.TONE_PROP_BEEP,45);}
 LinearLayout column(){LinearLayout r=new LinearLayout(this);r.setOrientation(LinearLayout.VERTICAL);return r;}
 void add(LinearLayout to,View v){to.addView(v,new LinearLayout.LayoutParams(-1,-2));}
 LinearLayout row(LinearLayout to){LinearLayout r=new LinearLayout(this);to.addView(r,new LinearLayout.LayoutParams(-1,-2));return r;}
 TextView label(String msg,int sz,int color,boolean bold){TextView v=new TextView(this);v.setText(msg);v.setTextSize(sz);v.setTextColor(color);if(bold)v.setTypeface(MEDIUM);return v;}
 Button button(LinearLayout row,String text,boolean primary,Runnable job){Button b=new Button(this);b.setText(text);b.setAllCaps(false);b.setTypeface(MEDIUM);b.setTextSize(13);b.setPadding(dp(3),0,dp(3),0);b.setMinWidth(0);b.setMinimumWidth(0);b.setSoundEffectsEnabled(false);
  b.setTextColor(primary?0xfffffcf5:INK);android.graphics.drawable.GradientDrawable shape=new android.graphics.drawable.GradientDrawable();shape.setColor(primary?ACCENT:PAPER);shape.setStroke(dp(1),primary?ACCENT:LINE);shape.setCornerRadius(dp(4));
  b.setBackground(new android.graphics.drawable.RippleDrawable(android.content.res.ColorStateList.valueOf(0x33305f4a),shape,null));
  LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,dp(44),1);lp.setMargins(dp(2),dp(3),dp(2),0);row.addView(b,lp);b.setOnClickListener(v->job.run());return b;
 }
 interface Pick {void run(int i);}
 void dialog(String title,String[] choices,int checked,Pick pick){AlertDialog.Builder b=new AlertDialog.Builder(this).setTitle(title);if(checked<0)b.setItems(choices,(d,i)->pick.run(i));else b.setSingleChoiceItems(choices,checked,(d,i)->{d.dismiss();pick.run(i);});b.setNegativeButton("Cancel",null).show();}
 void command(int n,int v){action(n,v);refresh();}
 void settings(){dialog("Settings",new String[]{"Engine strength","Time control","Board colors","Piece set","Move sound: "+(st[80]!=0?"On":"Off"),"Legal markers: "+(st[67]!=0?"On":"Off"),"About"},-1,i->{
  switch(i){case 0:dialog("Built-in engine strength",LEVELS,st[82],j->command(6,j));break;
  case 1:dialog("Time control (restarts clocks)",CLOCKS,st[83],j->command(7,j));break;
  case 2:dialog("Board colors",new String[]{"Sage","Slate","Plum"},st[65],j->command(4,j));break;
  case 3:dialog("Piece set",new String[]{"Chessnut","Letter tokens"},st[66],j->command(5,j));break;
  case 4:command(8,0);break;case 5:command(9,0);break;
  case 6:new AlertDialog.Builder(this).setTitle("Pocket Chess 1.0").setMessage("Fully offline. Built-in engine only on Android. White-positive evaluation.\n\nChessnut art: Alexis Luengas, Apache 2.0.").setPositiveButton("OK",null).show();break;}
 });}
 void files(){dialog("Game files",new String[]{"Open PGN file","Paste PGN","Save PGN file","Copy PGN","Load FEN","Copy FEN"},-1,i->{
  if(i==0 || i==2){Intent it=new Intent(i==0?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);it.addCategory(Intent.CATEGORY_OPENABLE);it.setType(i==0?"*/*":"application/x-chess-pgn");
   if(i==2)it.putExtra(Intent.EXTRA_TITLE,"game.pgn");try{startActivityForResult(it,i==0?1:2);}catch(ActivityNotFoundException e){toast("No file picker. Use Paste PGN or Copy PGN instead.");}}
  else if(i==1 || i==4){boolean fen=i==4;EditText edit=new EditText(this);edit.setInputType(InputType.TYPE_CLASS_TEXT|(fen?0:InputType.TYPE_TEXT_FLAG_MULTI_LINE));if(fen)edit.setText(reportText(0));
   AlertDialog d=new AlertDialog.Builder(this).setTitle(fen?"Load FEN":"Paste PGN").setView(edit).setNegativeButton("Cancel",null).setPositiveButton("Load",null).create();d.setOnShowListener(q->d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{if(load(edit.getText().toString(),fen)){refresh();d.dismiss();}else edit.setError(fen?"Invalid FEN. Check the six fields.":"Invalid standard PGN main line.");}));d.show();}
  else {String name=i==3?"PGN":"FEN";((ClipboardManager)getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText(name,reportText(i==3?1:0)));toast(name+" copied");}
 });}
 @Override protected void onActivityResult(int request,int result,Intent data){super.onActivityResult(request,result,data);if(result!=RESULT_OK || data==null || data.getData()==null)return;Uri u=data.getData();
  try{if(request==1){try(InputStream in=getContentResolver().openInputStream(u);ByteArrayOutputStream out=new ByteArrayOutputStream()){if(in==null)throw new IOException();byte[] b=new byte[4096];int n;while((n=in.read(b))!=-1){if(out.size()+n>262144)throw new IOException();out.write(b,0,n);}if(!load(new String(out.toByteArray(),StandardCharsets.UTF_8),false))throw new IOException();}toast("PGN loaded");}
   else if(request==2){try(OutputStream out=getContentResolver().openOutputStream(u,"wt")){if(out==null)throw new IOException();out.write(reportText(1).getBytes(StandardCharsets.UTF_8));}toast("PGN saved");}
  }catch(IOException|SecurityException e){toast(request==1?"Could not read a standard PGN main line (max 256 KB).":"Could not save PGN.");}refresh();
 }
 void toast(String t){Toast.makeText(this,t,Toast.LENGTH_SHORT).show();}
 static void put(TextView v,String s){if(!v.getText().toString().equals(s))v.setText(s);}
 static void enable(Button b,boolean on){b.setEnabled(on);b.setAlpha(on?1f:.55f);}
 String time(int t){return String.format(Locale.US,"%d:%02d",t/60,t%60);}
 void refresh(){int[] nextState=state();if(nextState==null)return;
  boolean changed=!java.util.Arrays.equals(st,nextState);st=nextState;boolean rev=st[84]>=0;
  put(mode,rev?"STUDY  /  GAME REVIEW":MODES[st[81]]); put(status,reportText(2)); put(eval,reportText(3));put(history,reportText(4));
  put(black,st[64]!=0?"WHITE"+(st[79]!=0?"   "+time(st[77]):""):"BLACK"+(st[79]!=0?"   "+time(st[78]):""));
  put(white,st[64]!=0?"BLACK"+(st[79]!=0?"   "+time(st[78]):""):"WHITE"+(st[79]!=0?"   "+time(st[77]):""));
  playControls.setVisibility(rev?View.GONE:View.VISIBLE);reviewControls.setVisibility(rev?View.VISIBLE:View.GONE);
  enable(undo,st[85]>0);enable(hint,st[89]==0);enable(reviewButton,st[85]>0);enable(claim,st[87]!=0);put(claim,st[90]!=0?"Cancel claim":"Claim draw");
  enable(prev,st[84]>0);enable(next,rev&&st[84]<st[85]);if(changed)board.invalidate();
 }
 final class Board extends View {
  Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG); RectF dest=new RectF();int cell,left; String glyphs=" PNBRQK";
  Board(){super(MainActivity.this);setContentDescription("Chessboard. Tap a piece, then its destination.");setSoundEffectsEnabled(false);setClickable(true);}
  @Override protected void onMeasure(int w,int h){int width=MeasureSpec.getSize(w);int edge=dp(12);int cap=Math.min(width-edge,getResources().getDisplayMetrics().heightPixels*7/10);cell=Math.max(1,cap/8);left=(width-8*cell+edge)/2;setMeasuredDimension(width,cell*8);}
  void rect(Canvas c,int x,int y,int w,int h,int col){p.setColor(col);c.drawRect(x,y,x+w,y+h,p);}
  @Override protected void onDraw(Canvas c){if(st==null)return;int size=cell*8;rect(c,left-dp(9),0,dp(6),size,INK);int share=(int)(size*(0.5+0.47*Math.tanh(st[76]/440.0)));
   rect(c,left-dp(8),st[64]!=0?1:size-share,dp(4),Math.max(1,share-1),0xfffdfae7);
   for(int row=0;row<8;row++)for(int f=0;f<8;f++){
    int sq=st[64]!=0?row*8+7-f:(7-row)*8+f,x=left+cell*f,y=cell*row;boolean dark=((f+row)&1)==1;
    int color=dark?D[st[65]]:L[st[65]];if(sq==st[69]||sq==st[70])color=dark?0xffa9ab51:0xffd8d68d;
    if(sq==st[71])color=0xffe27e6c;if(sq==st[68])color=0xff5eb592;if(sq==st[72]||sq==st[73])color=0xff76b9c5;rect(c,x,y,cell,cell,color);
    int pc=st[sq],a=Math.abs(pc);if(a>0){ Bitmap image=sprites[(pc>0?0:6)+a-1];
     if(st[66]==0 && image!=null){dest.set(x,y,x+cell,y+cell);p.setAlpha(255);c.drawBitmap(image,null,dest,p);}
     else {p.setColor(pc>0?0xfffcf4da:INK);c.drawCircle(x+cell/2f,y+cell/2f,cell*.34f,p);p.setColor(pc>0?INK:0xfffcf4da);p.setTextAlign(Paint.Align.CENTER);p.setTypeface(MEDIUM);p.setTextSize(cell*.45f);c.drawText(glyphs.substring(a,a+1),x+cell/2f,y+cell/2f-(p.ascent()+p.descent())/2,p);}
    }
    if(st[67]!=0 && ((st[74+sq/32] >>> (sq%32))&1)!=0){p.setColor(ACCENT);if(pc==0)c.drawCircle(x+cell/2f,y+cell/2f,cell*.095f,p);else{p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(dp(2));c.drawRect(x+dp(2),y+dp(2),x+cell-dp(2),y+cell-dp(2),p);p.setStyle(Paint.Style.FILL);}}
    p.setColor(INK);p.setTypeface(MEDIUM);p.setTextSize(Math.max(dp(8),cell*.23f));
    if(f==0){p.setTextAlign(Paint.Align.LEFT);c.drawText(String.valueOf(1+sq/8),x+dp(2),y-p.ascent(),p);}
    if(row==7){p.setTextAlign(Paint.Align.RIGHT);c.drawText(String.valueOf((char)('a'+sq%8)),x+cell-dp(2),y+cell-dp(2),p);}
   }
  }
  @Override public boolean onTouchEvent(android.view.MotionEvent ev){if(ev.getAction()!=MotionEvent.ACTION_UP)return true;
   if(st==null || st[84]>=0)return true;int x=(int)ev.getX()-left,y=(int)ev.getY();if(x<0||y<0||x>=8*cell||y>=8*cell)return true;performClick();int row=y/cell,col=x/cell;
   int r=select(st[64]!=0?row*8+7-col:(7-row)*8+col);if(r==1)beep();if(r==2)dialog("Promote to",new String[]{"Queen","Rook","Bishop","Knight"},-1,i->{if(promote(i)==1)beep();refresh();});refresh();return true;
  }
  @Override public boolean performClick(){super.performClick();return true;}
 }
}
