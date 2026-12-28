package org.finalfade.nds039lab;
import java.io.*;
import java.security.*;
import java.util.Locale;

/** Restricts the importer to plausible raw NDS images. Not a BIOS or compatibility check. */
final class CartridgeInput {
    static final long MAX=512L*1024*1024;
    static final class Identity {
        final String sha1,sha256; final long size;
        Identity(String a,String b,long n){sha1=a;sha256=b;size=n;}
    }
    static long u32(byte[] h,int o) {
        return (h[o]&255L)|((h[o+1]&255L)<<8)|((h[o+2]&255L)<<16)|((h[o+3]&255L)<<24);
    }
    static void validate(byte[] head,long size) throws IOException {
        if(head.length<512||size<512||size>MAX)throw new IOException("Expected a raw NDS image (512 bytes to 512 MiB).");
        if((head[0]=='P'&&head[1]=='K')||(head[0]==0x1f&&head[1]==(byte)0x8b))
            throw new IOException("Extract the .nds image first; archives and APKs cannot be loaded.");
        for(int off:new int[]{0x20,0x30}) {
            long start=u32(head,off),length=u32(head,off+12);
            if(start<512||start>size||length==0||length>size-start)
                throw new IOException("Invalid NDS executable offsets or truncated image.");
        }
    }
    private static String hex(byte[] b){
        StringBuilder s=new StringBuilder(b.length*2);
        for(byte v:b)s.append(String.format(Locale.ROOT,"%02x",v&255));return s.toString();
    }
    static Identity copyVerified(InputStream in,File temp) throws IOException {
        try {
            MessageDigest a=MessageDigest.getInstance("SHA-1"), b=MessageDigest.getInstance("SHA-256");
            byte[] header=new byte[512],buf=new byte[65536];int n,h=0;long size=0;
            try(FileOutputStream out=new FileOutputStream(temp)) {
                while((n=in.read(buf))!=-1) {
                    if(n==0)continue;
                    if(n>MAX-size)throw new IOException("Image exceeds 512 MiB.");
                    int take=Math.min(n,512-h);
                    if(take>0){System.arraycopy(buf,0,header,h,take);h+=take;}
                    if(h==512 && size<512) { // reject common archive signatures early
                        if(header[0]=='P'&&header[1]=='K')throw new IOException("Select an extracted .nds, not an APK or ZIP.");
                    }
                    out.write(buf,0,n);a.update(buf,0,n);b.update(buf,0,n);size+=n;
                }
                if(h<512)throw new IOException("Truncated NDS header.");
                validate(header,size);out.getFD().sync();
            }
            return new Identity(hex(a.digest()),hex(b.digest()),size);
        }catch(NoSuchAlgorithmException e){throw new IOException(e);}
        catch(IOException e){temp.delete();throw e;}
    }
}
