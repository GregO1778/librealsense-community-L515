package com.intel.realsense.camera;
import org.junit.Test;import static org.junit.Assert.*;import java.io.*;import java.nio.charset.StandardCharsets;
public class ScanPlyTest {
 float[] read(String s,int n)throws Exception{return ScanPly.read(new ByteArrayInputStream(s.getBytes(StandardCharsets.US_ASCII)),n);}
 String header(String props,int n){return "ply\nformat ascii 1.0\nelement vertex "+n+"\n"+props+"end_header\n";}
 String xyz="property float x\nproperty float y\nproperty float z\n";
 @Test public void rgbAndInvalidFlags()throws Exception{float[] p=read(header(xyz+"property uchar red\nproperty uchar green\nproperty uchar blue\nproperty uint validity_flags\n",2)+"1 2 3 255 128 0 3\n4 5 6 0 0 0 0\n",10);assertEquals(6,p.length);assertEquals(1,p[3],0);assertEquals(128/255f,p[4],0);}
 @Test public void reorderedProperties()throws Exception{float[] p=read(header("property float z\nproperty float x\nproperty float y\n",1)+"3 1 2\n",10);assertArrayEquals(new float[]{1,2,3},java.util.Arrays.copyOf(p,3),0);}
 @Test public void capAndNonfinite()throws Exception{float[] p=read(header(xyz,5)+"NaN 0 1\n1 0 1\n2 0 1\n3 0 1\n4 0 1\n",2);assertTrue(p.length<=12);for(float v:p)assertTrue(Float.isFinite(v));}
 @Test(expected=IOException.class) public void truncated()throws Exception{read(header(xyz,2)+"1 2 3\n",10);}
 @Test(expected=IOException.class) public void noXyz()throws Exception{read(header("property float q\n",1)+"1\n",10);}
 @Test(expected=IOException.class) public void binaryRejected()throws Exception{read("ply\nformat binary_little_endian 1.0\nelement vertex 0\nend_header\n",10);}
 @Test public void windowsLineEndings()throws Exception{assertEquals(6,read((header(xyz,1)+"1 2 3\n").replace("\n","\r\n"),10).length);}
 @Test public void modelConfidence()throws Exception{float[] p=read(header(xyz+"property uint observation_count\n",1)+"0 0 1 6\n",10);assertEquals(0,p[3],0);assertEquals(.9f,p[4],.00001f);}
}
