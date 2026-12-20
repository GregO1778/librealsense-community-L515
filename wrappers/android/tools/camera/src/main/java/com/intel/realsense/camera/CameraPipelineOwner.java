// License: Apache 2.0.
package com.intel.realsense.camera;
/** Owns exactly one camera pipeline, including unsuccessful/partial startup. */
final class CameraPipelineOwner implements AutoCloseable {
 interface Backend { void start() throws Exception; void stop(); void close(); }
 private Backend backend;private boolean started;
 CameraPipelineOwner(Backend backend){this.backend=java.util.Objects.requireNonNull(backend);}
 synchronized void start() throws Exception {if(backend==null)throw new IllegalStateException("Camera pipeline already closed");if(started)throw new IllegalStateException("Camera pipeline already started");try{backend.start();started=true;}catch(Exception failure){try{close();}catch(Exception cleanup){failure.addSuppressed(cleanup);}throw failure;}}
 synchronized boolean isOpen(){return backend!=null;}
 @Override public synchronized void close(){Backend current=backend;if(current==null)return;backend=null;started=false;RuntimeException failure=null;try{current.stop();}catch(RuntimeException stopFailure){failure=stopFailure;}try{current.close();}catch(RuntimeException closeFailure){if(failure!=null)failure.addSuppressed(closeFailure);else failure=closeFailure;}if(failure!=null)throw failure;}
}
