package git.artdeell.mojoexec;

import android.view.Surface;

public class MojoExec {
    public static native boolean prepareEgl(String eglPath, boolean useBypass, boolean useGles, int glesVersion);
    public static native void setDisplayParams(int width, int height, float hz);
    public static native void setUseTurnip(boolean enable);
    public static native void overrideQglConfigPath(String configPath);
    public static native void preloadVulkan();
    public static native void setNativeLibraryDir(String dir);
    public static native void setUseBigCoreAffinity(boolean enable);
    public static native boolean startHorizonEngine(Object activity, Surface surface, String configPath);
    public static native void updateHorizonWindow(Surface surface);
    public static native void destroyHorizonWindow();
}