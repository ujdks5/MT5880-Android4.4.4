package local.mt5880.tvime;

import android.inputmethodservice.InputMethodService;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.InputConnection;
import android.widget.Button;
import android.widget.LinearLayout;

// No network, storage, dictionaries, or logging. Let physical keys pass
// through the platform input method when no keyboard is visible.
public final class TvIme extends InputMethodService {
    static final String[] KEYS = {
        "1234567890","qwertyuiop","asdfghjkl.","zxcvbnm@-_",
        "!#$%&*+/?=","\u21e7\u232b\u2423\u21b5\u2715:;,()"
    };
    Button[][] buttons;
    int x=0,y=1;
    boolean upper;
    @Override public boolean onEvaluateFullscreenMode(){return false;}
    @Override public boolean onEvaluateInputViewShown(){return true;}
    @Override public View onCreateInputView(){
        LinearLayout panel=new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setBackgroundColor(0xff142036);
        buttons=new Button[KEYS.length][10];
        for(int j=0;j<KEYS.length;j++){
            LinearLayout row=new LinearLayout(this);
            panel.addView(row,new LinearLayout.LayoutParams(-1,-2));
            for(int i=0;i<10;i++){
                final int col=i,line=j;
                Button b=buttons[j][i]=new Button(this);
                b.setTextColor(0xffffffff);
                b.setTextSize(21);
                b.setAllCaps(false);
                b.setOnClickListener(new View.OnClickListener(){
                    public void onClick(View v){x=col;y=line;activate();refresh();}
                });
                row.addView(b,new LinearLayout.LayoutParams(0,58,1));
            }
        }
        refresh();
        return panel;
    }
    char key(int i,int j){
        char k=KEYS[j].charAt(i);
        return upper?Character.toUpperCase(k):k;
    }
    void refresh(){
        for(int j=0;j<KEYS.length;j++)for(int i=0;i<10;i++){
            Button b=buttons[j][i];
            String[] labels={"大小写","退格","空格","完成","收起"};
            b.setText(j==5 && i<5 ? labels[i] : String.valueOf(key(i,j)));
            b.setBackgroundColor(i==x && j==y?0xff007882:0xff142036);
        }
    }
    void activate(){
        InputConnection c=getCurrentInputConnection();
        if(c==null)return;
        if(y==5)switch(x){
            case 0: upper=!upper;return;
            case 1: sendDownUpKeyEvents(KeyEvent.KEYCODE_DEL);return;
            case 2: c.commitText(" ",1);return;
            case 3: if(!sendDefaultEditorAction(true))sendDownUpKeyEvents(KeyEvent.KEYCODE_ENTER);return;
            case 4: requestHideSelf(0);return;
        }
        c.commitText(String.valueOf(key(x,y)),1);
    }
    @Override public boolean onKeyDown(int code,KeyEvent e){
        if(buttons!=null && isInputViewShown()){
            switch(code){
                case KeyEvent.KEYCODE_DPAD_LEFT: x=(x+9)%10;break;
                case KeyEvent.KEYCODE_DPAD_RIGHT:x=(x+1)%10;break;
                case KeyEvent.KEYCODE_DPAD_UP:y=(y+KEYS.length-1)%KEYS.length;break;
                case KeyEvent.KEYCODE_DPAD_DOWN:y=(y+1)%KEYS.length;break;
                case KeyEvent.KEYCODE_DPAD_CENTER: case KeyEvent.KEYCODE_ENTER:
                    if(e.getRepeatCount()==0)activate();break;
                default:return super.onKeyDown(code,e);
            }
            refresh();
            return true;
        }
        return super.onKeyDown(code,e);
    }
    @Override public boolean onKeyUp(int code,KeyEvent e){
        if(isInputViewShown() && ((code>=19 && code<=23) || code==KeyEvent.KEYCODE_ENTER))return true;
        return super.onKeyUp(code,e);
    }
}
