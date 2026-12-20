package com.intel.realsense.camera;

/** Main-thread startup policy shared by lifecycle and permission-result paths. */
final class CameraConnectionFlow {
    interface Host {
        boolean hasCameraPermission();
        void requestCameraPermission();
        void initializeSdk();
        boolean validateDevice();
        void scheduleRetry();
        void showError(Exception error);
    }
    private final Host host;
    private boolean resumed, initialized, terminal;
    private int attempts;
    CameraConnectionFlow(Host host) { this.host = host; }
    void resume() { resumed=true; initialized=false; terminal=false; attempts=0; connect(); }
    void pause() { resumed=false; initialized=false; terminal=false; }
    void permissionResult(boolean granted) { if(resumed && granted) connect(); }
    void devicesChanged() { if(resumed) { terminal=false; attempts=0; connect(); } }
    void retry() { if(resumed) { terminal=false; attempts=0; connect(); } }
    void tick() { if(resumed && !terminal) connect(); }
    private void connect() {
        if(!resumed || terminal) return;
        if(!host.hasCameraPermission()) { host.requestCameraPermission(); return; }
        try {
            if(!initialized) { host.initializeSdk(); initialized=true; }
            terminal=host.validateDevice();
            if(!terminal && ++attempts < 15) host.scheduleRetry();
        } catch(Exception error) { initialized=false; host.showError(error); }
    }
}
