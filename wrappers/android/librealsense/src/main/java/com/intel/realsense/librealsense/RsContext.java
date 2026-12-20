package com.intel.realsense.librealsense;

import android.content.Context;

public class RsContext extends LrsClass{
    private static volatile DeviceWatcher mDeviceWatcher;
    private DeviceListener mListener;

    public static synchronized void init(Context context){
        if(mDeviceWatcher == null)
            mDeviceWatcher = new DeviceWatcher(context.getApplicationContext());
    }

    /** Recheck connected USB cameras, including devices whose permission was just granted. */
    public static synchronized void refreshDevices() {
        if (mDeviceWatcher != null) mDeviceWatcher.rescan();
    }

    /** USB notifications without creating an additional native context. */
    public static synchronized void addUsbDeviceListener(DeviceListener listener) {
        if (mDeviceWatcher != null) mDeviceWatcher.addListener(listener);
    }
    public static synchronized void removeUsbDeviceListener(DeviceListener listener) {
        if (mDeviceWatcher != null) mDeviceWatcher.removeListener(listener);
    }

    public static String getVersion(){
        return nGetVersion();
    }

    /**
     * @deprecated use {@link #queryDevices()} instead.
     */
    @Deprecated
    public int getDeviceCount() {
        return mDeviceWatcher.getDeviceCount();
    }

    public DeviceList queryDevices() {
        return queryDevices(ProductLine.ANY_INTEL);
    }

    public DeviceList queryDevices(ProductLine productLine) {
        DeviceWatcher watcher = mDeviceWatcher;
        if (watcher == null) return new DeviceList(nQueryDevices(mHandle, productLine.value()));
        synchronized (watcher) {
            return new DeviceList(nQueryDevices(mHandle, productLine.value()));
        }
    }

    public synchronized void setDevicesChangedCallback(DeviceListener listener) {
        removeDevicesChangedCallback();
        mListener = listener;
        if(mDeviceWatcher != null)
            mDeviceWatcher.addListener(mListener);
    }

    public synchronized void removeDevicesChangedCallback() {
        if(mListener != null && mDeviceWatcher != null)
            mDeviceWatcher.removeListener(mListener);
    }

    public RsContext() {
        mHandle = nCreate();
    }

    @Override
    public void close() {
        removeDevicesChangedCallback();
        nDelete(mHandle);
    }

    private static native long nCreate();
    private static native String nGetVersion();
    private static native long nQueryDevices(long handle, int mask);
    private static native void nDelete(long handle);
}
