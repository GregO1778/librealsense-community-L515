// License: Apache 2.0.
package com.intel.realsense.camera;
final class ScanCloudShaders {
 static final String VERTEX="precision highp float;attribute vec3 p;attribute vec3 c;uniform mat4 m;varying mediump vec3 color;void main(){gl_Position=m*vec4(p,1.0);gl_PointSize=3.0;color=c;}";
 static final String FRAGMENT="precision mediump float;varying mediump vec3 color;void main(){gl_FragColor=vec4(color,1.0);}";
}
