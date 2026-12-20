// License: Apache 2.0.
package com.intel.realsense.camera;
import java.io.*;
import java.util.*;
/** Deletes only a validated, selected scan inside this app's private files directory. */
final class ScanStorage {
 static void deleteScan(File filesDirectory, File selected) throws IOException {
  File root=filesDirectory.getCanonicalFile(), scan=selected.getCanonicalFile();
  if(!scan.getName().startsWith("scan-") || !root.equals(scan.getParentFile()) || !scan.isDirectory() || !new File(scan,"manifest.json").isFile())
   throw new IOException("Select a saved scan inside app storage");
  List<File> entries=new ArrayList<>(); collect(scan,scan,entries);
  for(int i=entries.size()-1;i>=0;i--) if(!entries.get(i).delete()) throw new IOException("Could not delete "+entries.get(i).getName()+"; remaining files retained");
 }
 private static void collect(File scan,File entry,List<File> entries) throws IOException {
  if(!entry.getAbsoluteFile().equals(entry.getCanonicalFile())) throw new IOException("Linked scan files cannot be deleted");
  String base=scan.getPath()+File.separator;
  if(!entry.equals(scan)&&!entry.getCanonicalPath().startsWith(base)) throw new IOException("File outside selected scan");
  entries.add(entry);
  if(entry.isDirectory()) {
   File[] children=entry.listFiles();if(children==null)throw new IOException("Cannot read scan directory");
   for(File child:children)collect(scan,child,entries);
  }
 }
}
