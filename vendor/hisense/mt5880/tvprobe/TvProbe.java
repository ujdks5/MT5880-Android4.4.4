import android.os.SystemClock;
import android.view.InputEvent;
import android.view.InputDevice;
import android.view.KeyEvent;
import java.io.RandomAccessFile;
import java.lang.reflect.Method;

public final class TvProbe {
    static String pan() throws Exception {
        RandomAccessFile f=new RandomAccessFile("/sys/class/graphics/fb0/pan","r");
        try{return f.readLine();}finally{f.close();}
    }
    public static void main(String[] args) throws Exception {
        if(args[0].equals("time")) {
            Class<?> cls=Class.forName("android.net.SntpClient");
            Object c=cls.newInstance();
            if(!(Boolean)cls.getMethod("requestTime",String.class,int.class).invoke(c,args[1],4000))
                throw new Exception("no NTP response");
            long time=(Long)cls.getMethod("getNtpTime").invoke(c)+SystemClock.elapsedRealtime()
                     -(Long)cls.getMethod("getNtpTimeReference").invoke(c);
            long delay=(Long)cls.getMethod("getRoundTripTime").invoke(c);
            if(delay<0 || delay>2000 || Math.abs(time-Long.parseLong(args[2]))>30000)
                throw new Exception("NTP check failed");
            if(!SystemClock.setCurrentTimeMillis(time))throw new Exception("clock update failed");
            System.out.println("SntpClient time="+time+" rtt="+delay+"ms readback="+System.currentTimeMillis());
            return;
        }
        if(!args[0].equals("pan"))throw new IllegalArgumentException();
        Class<?> cls=Class.forName("android.hardware.input.InputManager");
        Object im=cls.getMethod("getInstance").invoke(null);
        Method inject=cls.getMethod("injectInputEvent",InputEvent.class,int.class);
        for(int i=0;i<12;i++){
            Thread.sleep(700);
            String before=pan();
            int code=(i%4<2)?20:19;
            long start=SystemClock.uptimeMillis();
            for(int a=0;a<2;a++){
                KeyEvent e=new KeyEvent(start,SystemClock.uptimeMillis(),a,code,0,0,-1,0,0,InputDevice.SOURCE_DPAD);
                if(!(Boolean)inject.invoke(im,e,1))throw new Exception("input failed");
            }
            while(before.equals(pan()) && SystemClock.uptimeMillis()-start<450)Thread.sleep(2);
            System.out.println("key="+code+" firstFlipMs="+(SystemClock.uptimeMillis()-start)+" from="+before+" to="+pan());
        }
    }
}
