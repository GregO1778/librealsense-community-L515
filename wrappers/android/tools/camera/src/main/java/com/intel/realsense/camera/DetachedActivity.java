package com.intel.realsense.camera;

import android.Manifest;
import android.content.*;
import android.content.pm.PackageManager;
import android.hardware.usb.*;
import android.os.*;
import android.util.Log;
import android.widget.*;
import androidx.appcompat.app.AppCompatActivity;
import androidx.core.app.ActivityCompat;
import com.intel.realsense.librealsense.*;
import java.util.*;

public class DetachedActivity extends AppCompatActivity {
    private static final String TAG="librs camera detached";
    private static final int REQUEST_PERMISSIONS=1, PLAYBACK_REQUEST_CODE=1;
    private static final String MINIMAL_D400_FW_VERSION="5.10.0.0";
    private final Handler main=new Handler(Looper.getMainLooper());
    private RsContext mRsContext;
    private boolean mUpdating, refreshContext=true, resumed;
    private String lastError="", versionInfo="SDK/app version unavailable";
    private int lastSdkDeviceCount=-1;
    private final Map<ProductLine,String> mMinimalFirmwares=new HashMap<>();
    private final Runnable retry=()->DetachedActivity.this.flow.tick();
    private final CameraConnectionFlow flow=new CameraConnectionFlow(new CameraConnectionFlow.Host(){
        public boolean hasCameraPermission(){return checkSelfPermission(Manifest.permission.CAMERA)==PackageManager.PERMISSION_GRANTED;}
        public void requestCameraPermission(){ActivityCompat.requestPermissions(DetachedActivity.this,new String[]{Manifest.permission.CAMERA},REQUEST_PERMISSIONS);}
        public void initializeSdk(){
            RsContext.init(getApplicationContext());
            if(mRsContext==null)mRsContext=new RsContext();
            mRsContext.setDevicesChangedCallback(listener);
            RsContext.refreshDevices();
        }
        public boolean validateDevice(){return checkDevice();}
        public void scheduleRetry(){main.removeCallbacks(retry);main.postDelayed(retry,1000);}
        public void showError(Exception error){lastError=error.toString();Log.e(TAG,"Camera startup failed",error);showStatus("Camera opening failed. Tap Retry camera.");}
    });
    private final DeviceListener listener=new DeviceListener(){
        public void onDeviceAttach(){main.post(()->{refreshContext=true;flow.devicesChanged();});}
        public void onDeviceDetach(){main.post(()->{refreshContext=true;flow.devicesChanged();});}
    };
    @Override protected void onCreate(Bundle state){
        super.onCreate(state);setContentView(R.layout.activity_detached);
        mMinimalFirmwares.put(ProductLine.D400,MINIMAL_D400_FW_VERSION);
        findViewById(R.id.savedScanButton).setOnClickListener(v->startActivity(new Intent(this,ScanActivity.class)));
        findViewById(R.id.playbackButton).setOnClickListener(v->startActivityForResult(new Intent(this,PlaybackActivity.class),PLAYBACK_REQUEST_CODE));
        findViewById(R.id.retryCameraButton).setOnClickListener(v->{refreshContext=true;RsContext.refreshDevices();flow.retry();});
        findViewById(R.id.copyCameraDetailsButton).setOnClickListener(v->{((ClipboardManager)getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(ClipData.newPlainText("RealSense connection details",details()));Toast.makeText(this,"Connection details copied",Toast.LENGTH_SHORT).show();});
        try{versionInfo="librealsense "+RsContext.getVersion()+" / app "+getPackageManager().getPackageInfo(getPackageName(),0).versionName;((TextView)findViewById(R.id.versionsText)).setText(versionInfo);}catch(Exception e){Log.e(TAG,"Version query",e);}
    }
    @Override protected void onResume(){super.onResume();resumed=true;refreshContext=true;flow.resume();}
    @Override protected void onPause(){resumed=false;flow.pause();main.removeCallbacks(retry);if(mRsContext!=null){mRsContext.removeDevicesChangedCallback();if(!mUpdating){mRsContext.close();mRsContext=null;}}super.onPause();}
    @Override protected void onDestroy(){main.removeCallbacksAndMessages(null);super.onDestroy();}
    @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] results){
        super.onRequestPermissionsResult(request,permissions,results);
        if(request==REQUEST_PERMISSIONS){boolean granted=results.length>0&&results[0]==PackageManager.PERMISSION_GRANTED;if(!granted)showStatus("Camera permission is required to open the USB camera. Enable it in app settings, then tap Retry camera.");flow.permissionResult(granted);}
    }
    private boolean checkDevice(){
        if(!resumed)return false;if(mUpdating)return true;
        if(refreshContext){
            if(mRsContext!=null)mRsContext.close();
            mRsContext=new RsContext();mRsContext.setDevicesChangedCallback(listener);refreshContext=false;
        }
        try(DeviceList list=mRsContext.queryDevices()){
            lastError="";lastSdkDeviceCount=list.getDeviceCount();
            if(lastSdkDeviceCount==0){showStatus("Waiting for RealSense camera access.\nIf a camera is attached, tap Retry camera.");return false;}
            try(Device device=list.createDevice(0)){
                if(device==null){showStatus("USB camera detected; SDK could not open it. Tap Retry camera.");return false;}
                if(device.is(Extension.UPDATE_DEVICE)){mUpdating=true;FirmwareUpdateProgressDialog dialog=new FirmwareUpdateProgressDialog();dialog.setCancelable(false);dialog.show(getFragmentManager(),null);return true;}
                if(!validateFwVersion(device))return true;
                lastError="";Intent intent=new Intent(this,PreviewActivity.class);intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP|Intent.FLAG_ACTIVITY_SINGLE_TOP);intent.putExtra("keepalive",true);startActivity(intent);return true;
            }
        }
    }
    private void showStatus(String message){((TextView)findViewById(R.id.connectCameraText)).setText(message+"\n\n"+details());}
    private String details(){
        StringBuilder text=new StringBuilder(versionInfo).append("\nSDK camera count: ").append(lastSdkDeviceCount<0?"not queried":String.valueOf(lastSdkDeviceCount)).append("\nPhone: ").append(Build.MANUFACTURER).append(' ').append(Build.MODEL).append(" / Android ").append(Build.VERSION.RELEASE).append(" (API ").append(Build.VERSION.SDK_INT).append(")\nCamera permission: ").append(checkSelfPermission(Manifest.permission.CAMERA)==PackageManager.PERMISSION_GRANTED?"allowed":"not allowed");
        UsbManager manager=(UsbManager)getSystemService(USB_SERVICE);int count=0;
        for(UsbDevice d:manager.getDeviceList().values())if(UsbUtilities.isIntel(d)){count++;text.append("\nUSB camera VID/PID: ").append(String.format(java.util.Locale.US,"%04x/%04x",d.getVendorId(),d.getProductId())).append(" / USB permission: ").append(manager.hasPermission(d)?"allowed":"not allowed");}
        if(count==0)text.append("\nNo supported camera is visible to Android USB host.");
        if(!lastError.isEmpty())text.append("\nSDK error: ").append(lastError);
        return text.toString();
    }
    private boolean validateFwVersion(Device device){
        final String currFw = device.getInfo(CameraInfo.FIRMWARE_VERSION).split("\n")[0];
        final ProductLine pl = ProductLine.valueOf(device.getInfo(CameraInfo.PRODUCT_LINE));
        if(mMinimalFirmwares.containsKey(pl)){
            final String minimalFw = mMinimalFirmwares.get(pl);
            if(!compareFwVersion(currFw, minimalFw)){
                FirmwareUpdateDialog fud = new FirmwareUpdateDialog();
                Bundle bundle = new Bundle();
                bundle.putBoolean(getString(R.string.firmware_update_required), true);
                fud.setArguments(bundle);
                fud.show(getFragmentManager(), null);
                return false;
            }
        }

        SharedPreferences sharedPref = getSharedPreferences(getString(R.string.app_settings), Context.MODE_PRIVATE);
        boolean showUpdateMessage = sharedPref.getBoolean(getString(R.string.show_update_firmware), true);
        if (!showUpdateMessage || !device.supportsInfo(CameraInfo.RECOMMENDED_FIRMWARE_VERSION))
            return true;

        final String recommendedFw = device.getInfo(CameraInfo.RECOMMENDED_FIRMWARE_VERSION);
        if(!compareFwVersion(currFw, recommendedFw)){
            FirmwareUpdateDialog fud = new FirmwareUpdateDialog();
            fud.show(getFragmentManager(), null);
            return false;
        }
        return true;
    }

    private boolean compareFwVersion(String currFw, String otherFw){
        String[] sFw = currFw.split("\\.");
        String[] sRecFw = otherFw.split("\\.");
        for (int i = 0; i < sRecFw.length; i++) {
            if (Integer.parseInt(sFw[i]) > Integer.parseInt(sRecFw[i]))
                break;
            if (Integer.parseInt(sFw[i]) < Integer.parseInt(sRecFw[i])) {
                return false;
            }
        }
        return true;
    }

    public void onFwUpdateStatus(final boolean status){
        main.post(()->{mUpdating=false;if(!resumed&&mRsContext!=null){mRsContext.close();mRsContext=null;}Toast.makeText(this,status?"Firmware update done":"Firmware update failed",Toast.LENGTH_LONG).show();refreshContext=true;flow.retry();});
    }
}
