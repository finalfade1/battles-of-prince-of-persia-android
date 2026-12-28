package org.finalfade.nds039lab;
import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
public final class CartridgeInputTest {
    static void put(byte[] b,int o,int v){for(int i=0;i<4;i++)b[o+i]=(byte)(v>>>(i*8));}
    static byte[] header(){byte[] b=new byte[1024];put(b,0x20,512);put(b,0x2c,128);put(b,0x30,768);put(b,0x3c,128);return b;}
    static void require(boolean v){if(!v)throw new AssertionError();}
    static void reject(byte[] b,File tmp)throws Exception{
        try{CartridgeInput.copyVerified(new ByteArrayInputStream(b),tmp);throw new AssertionError("accepted invalid input");}
        catch(IOException expected){require(!tmp.exists());}
    }
    public static void main(String[] args)throws Exception {
        File dir=Files.createTempDirectory("cart039-test").toFile(),tmp=new File(dir,"input.tmp");
        byte[] valid=header(),original=valid.clone();
        CartridgeInput.Identity id=CartridgeInput.copyVerified(new ByteArrayInputStream(valid),tmp);
        require(id.size==1024&&id.sha1.matches("[0-9a-f]{40}")&&id.sha256.matches("[0-9a-f]{64}"));
        require(Arrays.equals(Files.readAllBytes(tmp.toPath()),original)&&Arrays.equals(valid,original));
        require(id.sha1.equals(hex(MessageDigest.getInstance("SHA-1").digest(original))));
        require(id.sha256.equals(hex(MessageDigest.getInstance("SHA-256").digest(original))));
        tmp.delete();
        reject(new byte[200],tmp);
        byte[] zip=header();zip[0]='P';zip[1]='K';reject(zip,tmp);
        byte[] gzip=header();gzip[0]=0x1f;gzip[1]=(byte)0x8b;reject(gzip,tmp);
        byte[] bad=header();put(bad,0x20,0xFFFFFF00);reject(bad,tmp);
        bad=header();put(bad,0x3c,0);reject(bad,tmp);
        bad=header();put(bad,0x2c,513);reject(bad,tmp);
        try{CartridgeInput.validate(header(),CartridgeInput.MAX+1);throw new AssertionError("accepted oversized input");}catch(IOException expected){}
        dir.delete();System.out.println("PASS: raw header bounds, SHA-1/SHA-256, exact immutable copy, truncated input, ZIP/APK, gzip, unsigned overflow, zero size, range overrun, max size");
    }
    static String hex(byte[] b){StringBuilder s=new StringBuilder();for(byte v:b)s.append(String.format("%02x",v&255));return s.toString();}
}
