package org.finalfade.nds039lab;
import android.content.*;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import java.io.*;

public final class ReportProvider extends ContentProvider {
    private static final String PATH="/nds039-lab-report.zip";
    @Override public boolean onCreate(){return true;}
    private File report(Uri uri) throws FileNotFoundException {
        if(!PATH.equals(uri.getPath()))throw new FileNotFoundException("Unknown report");
        File f=new File(getContext().getCacheDir(),"nds039-lab-report.zip");
        if(!f.isFile())throw new FileNotFoundException("No report");
        return f;
    }
    @Override public String getType(Uri uri){return PATH.equals(uri.getPath())?"application/zip":null;}
    @Override public ParcelFileDescriptor openFile(Uri uri,String mode)throws FileNotFoundException{
        if(!"r".equals(mode))throw new FileNotFoundException("Read only");
        return ParcelFileDescriptor.open(report(uri),ParcelFileDescriptor.MODE_READ_ONLY);
    }
    @Override public Cursor query(Uri uri,String[] projection,String sel,String[] args,String sort){
        try {
            File f=report(uri);String[] cols=projection==null?new String[]{OpenableColumns.DISPLAY_NAME,OpenableColumns.SIZE}:projection;
            MatrixCursor c=new MatrixCursor(cols);Object[] row=new Object[cols.length];
            for(int j=0;j<cols.length;j++){if(OpenableColumns.DISPLAY_NAME.equals(cols[j]))row[j]=f.getName();else if(OpenableColumns.SIZE.equals(cols[j]))row[j]=f.length();}
            c.addRow(row);return c;
        }catch(FileNotFoundException e){return null;}
    }
    @Override public Uri insert(Uri u,ContentValues v){throw new UnsupportedOperationException();}
    @Override public int update(Uri u,ContentValues v,String s,String[] a){throw new UnsupportedOperationException();}
    @Override public int delete(Uri u,String s,String[] a){throw new UnsupportedOperationException();}
}
