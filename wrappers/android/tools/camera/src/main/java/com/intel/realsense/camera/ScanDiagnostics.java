// License: Apache 2.0.
package com.intel.realsense.camera;
import android.content.Context;
import android.os.Build;
import android.util.Log;
final class ScanDiagnostics {
 private static String trace="";private static final int LIMIT=24000;
 static synchronized void begin(Context context){String version="unknown";try{version=context.getPackageManager().getPackageInfo(context.getPackageName(),0).versionName;}catch(Exception ignored){}trace="Scan startup diagnostics\nApp: "+version+"\nDevice: "+Build.MANUFACTURER+" "+Build.MODEL+" Android "+Build.VERSION.RELEASE+" API "+Build.VERSION.SDK_INT+"\n";save(context);}
 static synchronized void note(Context context,String message){Log.i("RealSenseScan",message);trace+=System.currentTimeMillis()+" "+message+"\n";if(trace.length()>LIMIT)trace=trace.substring(trace.length()-LIMIT);save(context);}
 static void failure(Context context,String phase,Throwable error){Log.e("RealSenseScan",phase,error);note(context,phase+"\n"+Log.getStackTraceString(error));}
 private static void save(Context context){context.getApplicationContext().getSharedPreferences("scan_diagnostics",Context.MODE_PRIVATE).edit().putString("last_trace",trace).apply();}
 static synchronized String details(Context context){return context.getApplicationContext().getSharedPreferences("scan_diagnostics",Context.MODE_PRIVATE).getString("last_trace","No scan startup attempt recorded.");}
}
