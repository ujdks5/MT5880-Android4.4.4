import java.net.*;
import java.io.*;
import java.security.*;
import java.security.cert.*;
import java.util.*;
import javax.net.ssl.*;

public class TLSProbe {
    static void check(boolean ok,String what) throws Exception {
        if (!ok) throw new Exception("FAIL "+what);
    }
    static SSLSocket connect(SSLSocketFactory f,String host)throws Exception {
        Socket raw=new Socket();
        raw.connect(new InetSocketAddress(host,443),8000);
        SSLSocket s=(SSLSocket) f.createSocket(raw,host,443,true);
        s.setSoTimeout(10000);
        return s;
    }
    static void test(String host) throws Exception {
        check(MessageDigest.getInstance("SHA-256").digest(new byte[0]).length==32,"SHA256");
        check(Security.getProvider("AndroidOpenSSL").getService("SSLContext","SSLv3")==null,"SSLv3");
        for (String name:new String[]{"Default","TLS","SSL","TLSv1.2","TLSv1.3","factory"}) {
            SSLSocketFactory f;
            if (name.equals("factory")) f=(SSLSocketFactory) SSLSocketFactory.getDefault();
            else {
                SSLContext c=SSLContext.getInstance(name);
                if (!name.equals("Default")) c.init(null,null,null);
                f=c.getSocketFactory();
            }
            SSLSocket s=(SSLSocket) f.createSocket();
            String versions=Arrays.toString(s.getEnabledProtocols());
            System.out.println(name+" "+s.getClass().getName()+" "+versions);
            check(versions.equals(name.equals("TLSv1.2")?"[TLSv1.2]":"[TLSv1.2, TLSv1.3]"),"protocols");
            s.close();
            if(!name.equals("Default") && !name.startsWith("TLSv"))continue;
            s=connect(f,host);
            try {
                if (name.equals("TLSv1.3")) s.setEnabledProtocols(new String[]{name});
                s.startHandshake();
                SSLSession session=s.getSession();
                HostnameVerifier v=HttpsURLConnection.getDefaultHostnameVerifier();
                check(v.verify(host,session) && !v.verify("mismatch.invalid",session),"hostname");
                System.out.println("verified "+name+" "+host+" "+session.getProtocol()+" "+session.getCipherSuite());
                check(session.getProtocol().equals(name.equals("TLSv1.2")?name:"TLSv1.3"),"negotiation");
            } finally {s.close();}
        }
        final boolean[] denied={false};
        SSLContext reject=SSLContext.getInstance("TLS");
        reject.init(null,new TrustManager[]{new X509TrustManager() {
            public X509Certificate[] getAcceptedIssuers(){return new X509Certificate[0];}
            public void checkClientTrusted(X509Certificate[] x,String a)throws CertificateException {throw new CertificateException();}
            public void checkServerTrusted(X509Certificate[] x,String a)throws CertificateException {denied[0]=true;throw new CertificateException("probe rejection");}
        }},null);
        SSLSocket bad=connect(reject.getSocketFactory(),host);
        try {bad.startHandshake();throw new Exception("invalid certificate accepted");}
        catch(SSLHandshakeException e){check(denied[0],"trust callback"); System.out.println("trust rejection OK");}
        finally {bad.close();}
        for(String method:new String[]{"GET","HEAD"}){
            HttpsURLConnection h=(HttpsURLConnection)new URL("https://"+host+"/").openConnection();
            h.setConnectTimeout(8000);h.setReadTimeout(10000);h.setRequestMethod(method);
            h.setInstanceFollowRedirects(false);h.setRequestProperty("Connection","close");
            try {
                int status=h.getResponseCode();
                System.out.println(host+" "+method+" "+status+" "+h.getCipherSuite()+" encoding="+h.getContentEncoding());
                check(status>=200 && status<400,"HTTP "+status);
                InputStream in=h.getInputStream();
                int first=in.read();in.close();
                check((first==-1)==method.equals("HEAD"),"body");
            } finally {h.disconnect();}
        }
        System.out.println("PASS "+host);
    }
    public static void main(String[] args) throws Exception {
        for(String host:args)test(host);
    }
}
