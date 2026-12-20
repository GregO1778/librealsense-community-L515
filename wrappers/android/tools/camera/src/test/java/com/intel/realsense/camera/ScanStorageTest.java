// License: Apache 2.0.
package com.intel.realsense.camera;
import org.junit.*;
import org.junit.rules.TemporaryFolder;
import java.io.*;
import java.nio.file.Files;
import static org.junit.Assert.*;
public class ScanStorageTest {
 @Rule public TemporaryFolder temp=new TemporaryFolder();
 private File scan(File parent,String name)throws Exception{File f=new File(parent,name);assertTrue(f.mkdir());assertTrue(new File(f,"manifest.json").createNewFile());return f;}
 @Test public void removesOnlySelectedScan()throws Exception{File root=temp.newFolder("files"),one=scan(root,"scan-one"),two=scan(root,"scan-two");File nested=new File(one,"images");assertTrue(nested.mkdir());Files.write(new File(nested,"depth.raw").toPath(),new byte[]{1,2});File exported=temp.newFile("export.zip");ScanStorage.deleteScan(root,one);assertFalse(one.exists());assertTrue(new File(two,"manifest.json").exists());assertTrue(exported.exists());}
 @Test public void refusesOutsideAppStorage()throws Exception{File root=temp.newFolder("files"),outside=scan(temp.getRoot(),"scan-outside");assertThrows(IOException.class,()->ScanStorage.deleteScan(root,outside));assertTrue(outside.exists());}
 @Test public void refusesAppFilesRoot()throws Exception{File root=temp.newFolder("scan-root");new File(root,"manifest.json").createNewFile();assertThrows(IOException.class,()->ScanStorage.deleteScan(root,root));assertTrue(root.exists());}
 @Test public void refusesOtherAppDirectory()throws Exception{File root=temp.newFolder("files"),other=scan(root,"settings");assertThrows(IOException.class,()->ScanStorage.deleteScan(root,other));assertTrue(other.exists());}
 @Test public void refusesUnrecognizedDirectory()throws Exception{File root=temp.newFolder("files"),unknown=new File(root,"scan-unknown");unknown.mkdir();assertThrows(IOException.class,()->ScanStorage.deleteScan(root,unknown));assertTrue(unknown.exists());}
}
