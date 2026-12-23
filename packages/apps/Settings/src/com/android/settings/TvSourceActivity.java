package com.android.settings;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.LocalSocket;
import android.net.LocalSocketAddress;
import android.os.Bundle;
import android.os.Handler;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;

public class TvSourceActivity extends Activity {
    private static final String[] SOURCES = {"HDMI 1", "HDMI 2", "VGA"};
    private static final int KEY_COLOR = 0xfff74dff;
    private final Handler handler = new Handler();
    private FrameLayout root;
    private LinearLayout menu;
    private TextView banner;
    private final TextView[] choices = new TextView[3];
    private int selected;
    private Session current;
    private float scale;

    private int px(int units) { return Math.round(units * scale); }
    private TextView label(String text, int size, int color) {
        TextView v = new TextView(this);
        v.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, px(size));
        v.setTextColor(color);
        v.setText(text);
        v.setIncludeFontPadding(false);
        return v;
    }
    private GradientDrawable panel(int color) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(px(12));
        return d;
    }
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(5894);
    }
    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) immersive();
    }
    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        immersive();
        scale = getResources().getDisplayMetrics().widthPixels / 1920f;
        root = new FrameLayout(this);
        menu = new LinearLayout(this);
        menu.setOrientation(LinearLayout.VERTICAL);
        TextView heading = label("信号源",60,Color.WHITE);
        heading.setTypeface(Typeface.DEFAULT_BOLD);
        heading.setPadding(0,0,0,px(48));
        menu.addView(heading);
        for (int i=0;i<SOURCES.length;i++) {
            final int index = i;
            TextView option = label(SOURCES[i],38,Color.WHITE);
            option.setGravity(Gravity.CENTER_VERTICAL);
            option.setPadding(px(36),0,0,0);
            option.setOnClickListener(new View.OnClickListener(){
                public void onClick(View v){ open(index); }
            });
            choices[i]=option;
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(px(680),px(102));
            lp.bottomMargin=px(16);
            menu.addView(option,lp);
        }
        TextView hint=label("上下选择     确认进入     返回退出",26,0xffb4c5d5);
        hint.setPadding(0,px(24),0,0);
        menu.addView(hint);
        root.addView(menu,new FrameLayout.LayoutParams(-2,-2,Gravity.CENTER));
        banner=label("",30,Color.WHITE);
        banner.setPadding(px(30),px(18),px(30),px(18));
        banner.setBackground(panel(0xff142432));
        FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.LEFT);
        lp.topMargin=lp.leftMargin=px(56);
        root.addView(banner,lp);
        setContentView(root);
        showMenu();
    }
    private void highlight() {
        for (int i=0;i<choices.length;i++){
            choices[i].setBackground(panel(i==selected?0xff83e4d2:0xff1c3043));
            choices[i].setTextColor(i==selected?0xff082329:0xffedf4ff);
        }
    }
    private void closeInput() {
        handler.removeCallbacks(hide);
        Session old=current;
        current=null;
        if(old!=null)old.disconnect();
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }
    private void showMenu() {
        closeInput();
        root.setBackgroundColor(0xff0c1725);
        banner.setVisibility(View.GONE);
        menu.setVisibility(View.VISIBLE);
        highlight();
    }
    private final Runnable hide=new Runnable(){
        public void run(){ banner.setVisibility(View.GONE); }
    };
    private void status(String text,boolean connected) {
        handler.removeCallbacks(hide);
        banner.setText(SOURCES[selected]+"    "+text);
        banner.setVisibility(View.VISIBLE);
        if(connected)handler.postDelayed(hide,3200);
    }
    private void open(int index) {
        closeInput();
        selected=index;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        menu.setVisibility(View.GONE);
        root.setBackgroundColor(Color.BLACK);
        status("正在连接…",false);
        current=new Session(index+1);
        current.start();
    }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int key=e.getKeyCode();
        if(key!=KeyEvent.KEYCODE_DPAD_UP && key!=KeyEvent.KEYCODE_DPAD_DOWN &&
           key!=KeyEvent.KEYCODE_DPAD_LEFT && key!=KeyEvent.KEYCODE_DPAD_RIGHT &&
           key!=KeyEvent.KEYCODE_ENTER && key!=KeyEvent.KEYCODE_DPAD_CENTER &&
           key!=KeyEvent.KEYCODE_BACK && key!=KeyEvent.KEYCODE_MENU)
            return super.dispatchKeyEvent(e);
        if(e.getAction()!=KeyEvent.ACTION_DOWN || e.getRepeatCount()>0)return true;
        if(current!=null){
            showMenu();
        }else if(key==KeyEvent.KEYCODE_BACK){
            finish();
        }else if(key==KeyEvent.KEYCODE_DPAD_CENTER || key==KeyEvent.KEYCODE_ENTER){
            open(selected);
        }else if(key!=KeyEvent.KEYCODE_MENU){
            int delta=key==KeyEvent.KEYCODE_DPAD_UP || key==KeyEvent.KEYCODE_DPAD_LEFT?-1:1;
            selected=(selected+delta+choices.length)%choices.length;
            highlight();
        }
        return true;
    }
    @Override protected void onPause() {
        showMenu();
        super.onPause();
    }

    private final class Session extends Thread {
        final LocalSocket socket=new LocalSocket();
        final int request;
        volatile boolean cancelled;
        Session(int request){ this.request=request; }
        void disconnect(){
            cancelled=true;
            try { socket.shutdownOutput(); } catch(IOException ignored) {}
            try { socket.close(); } catch(IOException ignored) {}
        }
        void update(final boolean signal,final String message){
            handler.post(new Runnable(){
                public void run(){
                    if(current!=Session.this)return;
                    root.setBackgroundColor(signal?KEY_COLOR:Color.BLACK);
                    status(message,signal);
                }
            });
        }
        @Override public void run(){
            try{
                socket.connect(new LocalSocketAddress("mt5880.inputs"));
                if(cancelled)return;
                if(socket.getPeerCredentials().getUid()!=0)throw new IOException();
                socket.setSoTimeout(12000);
                socket.getOutputStream().write(request);
                BufferedReader reader=new BufferedReader(new InputStreamReader(socket.getInputStream(),"US-ASCII"));
                String previous="";
                int attempts=0;
                while(!cancelled){
                    String line=reader.readLine();
                    if(line==null)throw new IOException();
                    if(line.equals(previous))continue;
                    String[] fields=line.split(" ");
                    if(fields.length!=3)throw new IOException();
                    boolean signal=!fields[0].equals("0") && !fields[1].equals("0");
                    if(!signal && attempts++<4)continue;
                    previous=line;
                    update(signal,signal ? fields[0]+" × "+fields[1]+"    "+fields[2]+" Hz"
                            : "无信号    请检查连接    返回键切换");
                }
            }catch(IOException e){
                if(!cancelled)update(false,"连接失败    按返回键重试");
            }finally{
                try{socket.close();}catch(IOException ignored){}
            }
        }
    }
}
