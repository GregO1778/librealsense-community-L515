// License: Apache 2.0.
package com.intel.realsense.camera;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
/** Reads the application's ASCII PLY exports, honoring property order and validity flags. */
final class ScanPly {
 static float[] read(File file,int maximum)throws IOException {try(InputStream in=new FileInputStream(file)){return read(in,maximum);}}
 static float[] read(InputStream input,int maximum)throws IOException {
  if(maximum<1||maximum>60000)throw new IOException("Invalid display point limit");
  try(BufferedReader reader=new BufferedReader(new InputStreamReader(input,StandardCharsets.US_ASCII))){
   if(!"ply".equals(reader.readLine()))throw new IOException("Not a PLY file");
   List<String> properties=new ArrayList<>();String line;int vertices=-1;boolean vertex=false,ascii=false,ended=false;
   for(int n=0;n<256&&(line=reader.readLine())!=null;n++){String[] p=line.trim().split("\\s+");if(line.equals("format ascii 1.0"))ascii=true;if(p.length>=3&&p[0].equals("element")){vertex=p[1].equals("vertex");if(vertex){try{vertices=Integer.parseInt(p[2]);}catch(NumberFormatException e){throw new IOException("Invalid vertex count",e);}}}if(vertex&&p.length==3&&p[0].equals("property"))properties.add(p[2]);if(line.equals("end_header")){ended=true;break;}}
   if(!ascii||!ended||vertices<0||vertices>5000000||properties.size()>32)throw new IOException("Unsupported PLY header");
   int x=properties.indexOf("x"),y=properties.indexOf("y"),z=properties.indexOf("z"),r=properties.indexOf("red"),g=properties.indexOf("green"),b=properties.indexOf("blue"),valid=properties.indexOf("validity_flags"),observations=properties.indexOf("observation_count");if(x<0||y<0||z<0)throw new IOException("Missing XYZ");
   int stride=Math.max(1,(vertices+maximum-1)/maximum),count=0;float[] out=new float[Math.min(vertices,maximum)*6];
   for(int i=0;i<vertices;i++){line=reader.readLine();if(line==null)throw new IOException("Truncated PLY vertices");if(i%stride!=0)continue;String[] p=line.trim().split("\\s+");if(p.length<properties.size())throw new IOException("Truncated PLY row");try{int flags=valid<0?1:Integer.parseInt(p[valid]);float xx=Float.parseFloat(p[x]),yy=Float.parseFloat(p[y]),zz=Float.parseFloat(p[z]);if((flags&1)==0||!Float.isFinite(xx)||!Float.isFinite(yy)||!Float.isFinite(zz))continue;out[count++]=xx;out[count++]=yy;out[count++]=zz;
     if(r>=0&&g>=0&&b>=0&&(valid<0||(flags&2)!=0)){out[count++]=channel(p[r]);out[count++]=channel(p[g]);out[count++]=channel(p[b]);}else if(observations>=0){float confidence=Math.max(0,Math.min(1,Float.parseFloat(p[observations])/6));out[count++]=1-confidence;out[count++]=.4f+.5f*confidence;out[count++]=.9f;}else{out[count++]=.65f;out[count++]=.8f;out[count++]=.95f;}
    }catch(NumberFormatException e){throw new IOException("Invalid PLY value",e);}}
   return Arrays.copyOf(out,count);
  }
 }
 private static float channel(String value)throws IOException{float c=Float.parseFloat(value);if(!Float.isFinite(c)||c<0||c>255)throw new IOException("Invalid RGB");return c/255;}
}
