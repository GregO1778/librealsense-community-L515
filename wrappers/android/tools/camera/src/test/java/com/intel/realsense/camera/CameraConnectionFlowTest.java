package com.intel.realsense.camera;
import org.junit.Test;
import static org.junit.Assert.*;
public class CameraConnectionFlowTest {
 static final class Host implements CameraConnectionFlow.Host {
  boolean permission,available,fail;int requested,initialized,queries,retries,errors;
  public boolean hasCameraPermission(){return permission;}
  public void requestCameraPermission(){requested++;}
  public void initializeSdk(){initialized++;if(fail)throw new IllegalStateException("SDK init failed");}
  public boolean validateDevice(){assertTrue(initialized>0);queries++;return available;}
  public void scheduleRetry(){retries++;}
  public void showError(Exception error){errors++;}
 }
 @Test public void firstPermissionGrantRunsFullInitialization(){Host h=new Host();CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();assertEquals(1,h.requested);assertEquals(0,h.initialized);h.permission=true;h.available=true;f.permissionResult(true);assertEquals(1,h.initialized);assertEquals(1,h.queries);}
 @Test public void delayedEnumerationRetriesUntilCameraAppears(){Host h=new Host();h.permission=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();f.tick();assertEquals(2,h.queries);h.available=true;f.tick();f.tick();assertEquals(3,h.queries);assertEquals(1,h.initialized);}
 @Test public void lateUsbGrantTriggersQueryWithoutAnotherResume(){Host h=new Host();h.permission=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();h.available=true;f.devicesChanged();assertEquals(2,h.queries);}
 @Test public void pausedActivityIgnoresCallbacksAndRetries(){Host h=new Host();h.permission=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();f.pause();int queries=h.queries;f.devicesChanged();f.tick();f.permissionResult(true);assertEquals(queries,h.queries);}
 @Test public void deniedCameraPermissionDoesNotInitializeSdk(){Host h=new Host();CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();f.permissionResult(false);assertEquals(0,h.initialized);assertEquals(0,h.queries);}
 @Test public void retryRecoversInitializationFailure(){Host h=new Host();h.permission=true;h.fail=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();assertEquals(1,h.errors);h.fail=false;h.available=true;f.retry();assertEquals(2,h.initialized);assertEquals(1,h.queries);}
 @Test public void backgroundThenResumeReinitializesClosedContext(){Host h=new Host();h.permission=true;h.available=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();f.pause();f.resume();assertEquals(2,h.initialized);assertEquals(2,h.queries);}
 @Test public void automaticRetriesAreBoundedAndManualRetryStillWorks(){Host h=new Host();h.permission=true;CameraConnectionFlow f=new CameraConnectionFlow(h);f.resume();for(int i=1;i<15;i++)f.tick();assertEquals(14,h.retries);h.available=true;f.retry();assertEquals(16,h.queries);}
}
