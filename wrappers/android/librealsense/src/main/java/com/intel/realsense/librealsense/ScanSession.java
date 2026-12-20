// License: Apache 2.0. See LICENSE in the repository root.
package com.intel.realsense.librealsense;
/** Versioned scanner-local scan package. This class does not estimate a global trajectory. */
public final class ScanSession implements AutoCloseable {
 static {System.loadLibrary("realsense2");System.loadLibrary("realsense-scan");}
 /** Forces native dependency verification before a camera is opened. */
 public static void ensureAvailable() {}
 private long handle;
 public ScanSession(String newDirectory,String projectJson,double rate,Device device){handle=nCreate(newDirectory,projectJson,rate,device==null?0:device.getHandle());}
 public synchronized void frame(Frame frame){if(handle!=0)nFrame(handle,frame.getHandle());}
 public synchronized void nmea(String line){if(handle!=0)nNmea(handle,line);}
 public synchronized void location(String json){if(handle!=0)nLocation(handle,json);}
 public synchronized String status(){return handle==0?"{\"closed\":true}":nStatus(handle);}
 public static String prepareAtlascan(String directory){return nPrepareAtlascan(directory);}
 private static native String nPrepareAtlascan(String directory);
 public static String correctLoops(String directory){return nCorrectLoops(directory);}
 private static native String nCorrectLoops(String directory);
 public synchronized float[] modelPoints(){return handle==0?new float[0]:nModel(handle);}
 public synchronized void stop(){if(handle!=0)nStop(handle);}
 public synchronized void close(){if(handle!=0){nDelete(handle);handle=0;}}
 private static native float[] nModel(long session);
 private static native long nCreate(String folder,String project,double rate,long device);
 private static native void nFrame(long session,long frame);
 private static native void nNmea(long session,String line);
 private static native void nLocation(long session,String json);
 private static native String nStatus(long session);
 private static native void nStop(long session);
 private static native void nDelete(long session);
}
