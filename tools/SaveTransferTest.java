package org.finalfade.bpop;

import java.io.*;
import java.util.Arrays;

public final class SaveTransferTest {
    private static void reject(InputStream in,OutputStream out,boolean state) {
        try { SaveTransfer.copy(in,out,state); throw new AssertionError("Accepted broken transfer"); }
        catch (IOException expected) {}
    }
    public static void main(String[] args) throws Exception {
        byte[] sample = new byte[135798];
        byte[] header = "NDSSTATE".getBytes("US-ASCII");
        System.arraycopy(header,0,sample,0,8);
        sample[sample.length-1]=79;
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        SaveTransfer.copy(new ByteArrayInputStream(sample) {
            @Override public int read(byte[] b,int off,int len) {
                return super.read(b,off,Math.min(3,len));
            }
        },out,true);
        assert Arrays.equals(sample,out.toByteArray());
        reject(null,out,true);
        reject(new ByteArrayInputStream(sample),null,true);
        reject(new ByteArrayInputStream(header),out,true);
        reject(new ByteArrayInputStream(new byte[8192]),out,true);
        reject(new ByteArrayInputStream(new byte[8193]),out,false);
        reject(new ByteArrayInputStream(new byte[8191]),out,false);
        out.reset();
        SaveTransfer.copy(new ByteArrayInputStream(new byte[8192]),out,false);
        assert out.size()==8192;
        reject(new ByteArrayInputStream(sample),new OutputStream() {
            public void write(int b) throws IOException { throw new IOException("Device full"); }
        },true);
        reject(new InputStream(){
            public int read() throws IOException { throw new IOException("Interrupted read"); }
        },out,true);
        byte[] large=new byte[SaveTransfer.LIMIT+1];
        System.arraycopy(header,0,large,0,8);
        reject(new ByteArrayInputStream(large),new OutputStream(){
            public void write(int b) {}
            public void write(byte[] b,int off,int len) {}
        },true);
        System.out.println("Backup stream checks passed (short reads, headers, sizes, interrupted I/O).");
    }
}
