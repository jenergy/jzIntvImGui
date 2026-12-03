package com.jzintvimgui;

import android.Manifest;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.provider.Settings;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.RoundedCorner;
import android.view.View;
import android.view.ViewTreeObserver;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;
import android.widget.Toast;
import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.HashMap;

public class MainActivity extends org.libsdl.app.SDLActivity {

    /* A fancy way of getting the class name */
    private static final String TAG = MainActivity.class.getSimpleName();

    private static final String PROPERTY_FILE_NAME = "jzIntvImGui.ini";
    // The official ini in the APK (app/bin): copied as PROPERTY_FILE_NAME only when there is none (or on "Overwrite")
    private static final String DEFAULT_PROPERTY_FILE_NAME = "jzIntvImGui.default.ini";

    /* A list of assets to copy to internal directory */
    private static final String[] ASSET_NAMES = new String[]{DEFAULT_PROPERTY_FILE_NAME};

    private static File internalSdFile = null;

    private static File externalSdFile = null;

    private static File propertiesFile = null;

    private View contentView;

    private boolean isKeyboardShowing = false;

    private boolean hardware_keyboard_available = false;

    private boolean wait_for_change_configuration = false;

    // True from the request of "All files access" (Android 11+) until the user is back from the settings page
    private boolean waitingForAllFilesAccess = false;
    // True once the settings page has really covered the app (the first onResume() after onCreate() comes before)
    private boolean leftForAllFilesAccess = false;

    @Override
    protected String[] getArguments() {
        return new String[]{getFilesDir().getAbsolutePath()};
    }

    private void toggleKeyboardVisibility() {
        View view = this.getCurrentFocus();
        if (view != null) {
            InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            imm.toggleSoftInput(InputMethodManager.SHOW_FORCED, 0);
        }
    }

    private void forceCloseSoftKeyboard() {
        View view = this.getCurrentFocus();
        if (view != null) {
            InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            imm.hideSoftInputFromWindow(view.getWindowToken(), 0);
        }
    }

    private void handleSoftKeyboardHook() {
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);
        contentView = getWindow().getDecorView();
        contentView.getViewTreeObserver().addOnGlobalLayoutListener(
                new ViewTreeObserver.OnGlobalLayoutListener() {
                    @Override
                    public void onGlobalLayout() {
                        Rect r = new Rect();
                        contentView.getWindowVisibleDisplayFrame(r);
                        int screenHeight = contentView.getRootView().getHeight();

                        int keypadHeight = screenHeight - r.bottom;
                        if (keypadHeight > screenHeight * 0.15) { // 0.15 ratio is perhaps enough to determine keypad height.
                            // keyboard is opened
                            if (!isKeyboardShowing && !wait_for_change_configuration) {
                                isKeyboardShowing = true;
                                Log.d(TAG, "Soft keyboard is open");
                            }
                        } else {
                            // keyboard is closed
                            if (isKeyboardShowing && !wait_for_change_configuration) {
                                isKeyboardShowing = false;
                                Log.d(TAG, "Soft keyboard is closed");
                                setClosedSoftKeyboard();
                            }
                        }
                    }
                });
    }

    private boolean isHardwareKeyboardAvailable() { return getResources().getConfiguration().keyboard != Configuration.KEYBOARD_NOKEYS; }

    private Handler usbDevicesHandler = null;
    HashMap<String, Integer> usbMap = new HashMap<>();

    private void manageUsb(boolean silence) {
        StringBuilder sbDisconnected = new StringBuilder();
        StringBuilder sbConnected = new StringBuilder();
        UsbManager usbManager = (UsbManager) getSystemService(Context.USB_SERVICE);
        HashMap<String, UsbDevice> deviceMap = usbManager.getDeviceList();
        HashMap<String, Integer> newUsbMap = new HashMap<>();
        for (String s : deviceMap.keySet()) {
            String productName = deviceMap.get(s).getProductName();
            int oldVal = newUsbMap.get(productName) == null ? 0 : newUsbMap.get(productName).intValue();
            newUsbMap.put(productName, oldVal + 1);
        }

        for (String s : usbMap.keySet()) {
            int before = usbMap.get(s) == null ? 0 : usbMap.get(s).intValue();
            int now = newUsbMap.get(s) == null ? 0 : newUsbMap.get(s).intValue();
            if (before > now) {
                for (int i = now; i < before; i++) {
                    if (sbDisconnected.length() == 0) {
                        sbDisconnected.append("\nDisconnected:");
                    }
                    sbDisconnected.append("\n").append(s);
                }
            }
        }

        boolean old_hardware_keyboard_available = hardware_keyboard_available;
        hardware_keyboard_available = false;
        for (String s : newUsbMap.keySet()) {
            int now = newUsbMap.get(s) == null ? 0 : newUsbMap.get(s).intValue();
            int before = usbMap.get(s) == null ? 0 : usbMap.get(s).intValue();
            if (s.toLowerCase().contains("keyboard")) {
                // WEEAK
                hardware_keyboard_available = true;
            }
            if (before < now) {
                for (int i = before; i < now; i++) {
                    if (sbConnected.length() == 0) {
                        if (!silence) {
                            sbConnected.append("\nConnected:");
                        } else {
                            sbConnected.append("\nDetected:");
                        }
                    }
                    sbConnected.append("\n").append(s);
                }
            }
        }

        hardware_keyboard_available |= isHardwareKeyboardAvailable();
        if (hardware_keyboard_available) {
            forceCloseSoftKeyboard();
        }

        String msg = sbDisconnected.toString().trim() + sbConnected.toString().trim();
        if (msg.length() > 0) {
            showToast(msg);
        }
        usbMap = newUsbMap;

        if (hardware_keyboard_available && !old_hardware_keyboard_available) {
            enableTextInputForPhysicalKeyboard();
        } else if (!hardware_keyboard_available && old_hardware_keyboard_available) {
            disableTextInputForPhysicalKeyboard();
            forceFullScreen();
        }
    }

    private Handler tickHandlerLong = null;
    private Handler tickHandlerShort = null;
    private boolean tickLongFirst = true;
    private boolean tickShortFirst = true;

    private void handleTickHookLong() {
        if (tickHandlerLong == null) {
            tickHandlerLong = new Handler();
        }
        tickHandlerLong.postDelayed(new Runnable() {
            @Override
            public void run() {
                manageUsb(tickLongFirst);
                tickLongFirst = false;
                handleTickHookLong();
            }
        }, 1500);
    }

    private void handleTickHookShort() {
        if (tickHandlerShort == null) {
            tickHandlerShort = new Handler();
        }
        tickHandlerShort.postDelayed(new Runnable() {
            @Override
            public void run() {
                if (!wait_for_change_configuration) {
                    forceFullScreen();
                }
                if (tickShortFirst) {
                    forceCloseSoftKeyboard();
                }
                tickShortFirst = false;
                handleTickHookShort();
            }
        }, 500);
    }

    // The app draws on the whole screen (forceFullScreen()), but the GUI stays out of the band of the camera hole and of
    // the rounded corners (point 9 of the todo list): the safe insets of the hole (Android 9+) and the radius of the corners
    // (Android 12+), side by side as the layout of SDL gets them, go to the native code. Android sends them again at every
    // rotation, also by 180 degrees, when the size of the window does not change. Also where the hole is along the top
    // edge (from x to x, -1 if there is none there): the gear of the configuration stays beside it (point 9)
    private void handleScreenEdgesHook() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P || mLayout == null) {
            return;
        }
        mLayout.setOnApplyWindowInsetsListener(new View.OnApplyWindowInsetsListener() {
            @Override
            public WindowInsets onApplyWindowInsets(View v, WindowInsets insets) {
                int[] hole = {0, 0, 0, 0};
                int holeTopFrom = -1;
                int holeTopTo = -1;
                DisplayCutout cutout = insets.getDisplayCutout();
                if (cutout != null) {
                    hole = new int[]{cutout.getSafeInsetLeft(), cutout.getSafeInsetTop(), cutout.getSafeInsetRight(),
                            cutout.getSafeInsetBottom()};
                    for (Rect r : cutout.getBoundingRects()) {
                        if (!r.isEmpty() && r.top <= 0) {
                            holeTopFrom = holeTopFrom < 0 ? r.left : Math.min(holeTopFrom, r.left);
                            holeTopTo = Math.max(holeTopTo, r.right);
                        }
                    }
                }
                int[] corner = {0, 0, 0, 0};
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                    corner = getCornerRadiusBySide(insets);
                }
                setScreenEdges(hole[0], hole[1], hole[2], hole[3], corner[0], corner[1], corner[2], corner[3], holeTopFrom,
                        holeTopTo);
                return v.onApplyWindowInsets(insets);
            }
        });
    }

    // Largest radius of the rounded corners of each side: left, top, right, bottom (Android 12+)
    private static int[] getCornerRadiusBySide(WindowInsets insets) {
        int topLeft = getCornerRadius(insets, RoundedCorner.POSITION_TOP_LEFT);
        int topRight = getCornerRadius(insets, RoundedCorner.POSITION_TOP_RIGHT);
        int bottomRight = getCornerRadius(insets, RoundedCorner.POSITION_BOTTOM_RIGHT);
        int bottomLeft = getCornerRadius(insets, RoundedCorner.POSITION_BOTTOM_LEFT);
        return new int[]{Math.max(topLeft, bottomLeft), Math.max(topLeft, topRight), Math.max(topRight, bottomRight),
                Math.max(bottomLeft, bottomRight)};
    }

    private static int getCornerRadius(WindowInsets insets, int position) {
        RoundedCorner corner = insets.getRoundedCorner(position);
        return corner == null ? 0 : corner.getRadius();
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        handleScreenEdgesHook();
        handleSoftKeyboardHook();
        handleTickHookLong();
        handleTickHookShort();
        toastHandler = new Handler();
        setPaths();
        initApplicationNative();
        boolean permissionOk = isStoragePermissionGranted();
        if (permissionOk) {
            onOkPermission(false);
        } else {
            requestStoragePermission();
        }
    }

    // Android 11+ (targetSdk >= 30): ROMs and configuration in any folder need "All files access"
    // (MANAGE_EXTERNAL_STORAGE), granted by the user in a page of the system settings. Before Android 11:
    // the classic WRITE_EXTERNAL_STORAGE permission.
    private void requestStoragePermission() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            waitingForAllFilesAccess = true;
            try {
                startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                        Uri.parse("package:" + getPackageName())));
            } catch (ActivityNotFoundException e) {
                try {
                    startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                } catch (ActivityNotFoundException e2) {
                    // Some devices (for example Fire TV) have no such page: the permission can be given with adb
                    waitingForAllFilesAccess = false;
                    showNoAllFilesAccessPage();
                }
            }
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            requestPermissions(new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, 1);
        }
    }

    private void showNoAllFilesAccessPage() {
        new AlertDialog.Builder(this)
                .setMessage("jzIntvImGui needs the \"All files access\" permission to read the roms, but this device "
                        + "has no settings page for it. Give it from a computer with:\n\n"
                        + "adb shell appops set --uid " + getPackageName() + " MANAGE_EXTERNAL_STORAGE allow\n\n"
                        + "and start jzIntvImGui again.")
                .setCancelable(false)
                .setPositiveButton("Exit", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int which) {
                        exitApp();
                    }
                }).show();
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (waitingForAllFilesAccess) {
            leftForAllFilesAccess = true;
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (waitingForAllFilesAccess && leftForAllFilesAccess) {
            // Back from the system settings page
            waitingForAllFilesAccess = false;
            leftForAllFilesAccess = false;
            if (isStoragePermissionGranted()) {
                onOkPermission(true);
            } else {
                showToastExitNoPermission();
            }
        }
    }

    // The SDL 2.0.12 used before was changed so that the system bars were not hidden again 2 seconds after they
    // appeared (rehideSystemUi): same thing without touching SDL. The app manages the full screen by itself
    // (forceFullScreen()).
    @Override
    public void onSystemUiVisibilityChange(int visibility) {
    }

    private void showToastExitNoPermission() {
        final Toast toast = Toast.makeText(getContext(), "Unable to continue without permission", Toast.LENGTH_SHORT);
        toast.show();

        Handler handler = new Handler();
        handler.postDelayed(new Runnable() {
            @Override
            public void run() {
                toast.cancel();
                exitApp();
            }
        }, 2000);
    }

    // No ini (first start) or "Overwrite": the official ini becomes the ini, then the resources are updated as for a new
    // version of the app, the missing and the changed ones (before, only the missing ones were copied: after
    // "Overwrite" the resources changed by the new version stayed old)
    private void handleForCopyAssets() {
        Toast.makeText(getContext(), "Copying data to sd:/jzIntvImGui, please wait for a couple of seconds...", Toast.LENGTH_LONG).show();
        Handler handler = new Handler();
        handler.postDelayed(new Runnable() {
            @Override
            public void run() {
                copyDefaultIni();
                updateResourcesAndStart();
            }
        }, 500);
    }

    // The resources (images, hackfiles, fonts...) are copied from the APK to the configuration folder at the first start
    // only, and before only the missing files: after an update of the app the new and the changed resources never
    // arrived (and "Overwrite" overwrote the ini, with the configuration and the game database). Now, the first time a
    // new APK starts, the missing and the changed resources are copied (the old file is kept as <name>.bak); here the
    // ini is never touched (the native part adds to it the new games of the official ini, add_new_games_of_default_ini).
    // The APK is recognized by its install time (PackageInfo.lastUpdateTime).
    private static final String PREFERENCES = "jzintvimgui";
    private static final String RESOURCES_UPDATED_FOR = "resources_updated_for";
    private static final String RESOURCES_STATE = "resources_state.txt"; // in the private folder of the app (ResourcesState)

    private long getAppUpdateTime() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
        } catch (PackageManager.NameNotFoundException e) {
            return 0;
        }
    }

    private boolean resourcesNeedUpdate() {
        return getSharedPreferences(PREFERENCES, MODE_PRIVATE).getLong(RESOURCES_UPDATED_FOR, -1) != getAppUpdateTime();
    }

    private void markResourcesUpdated() {
        getSharedPreferences(PREFERENCES, MODE_PRIVATE).edit().putLong(RESOURCES_UPDATED_FOR, getAppUpdateTime()).apply();
    }

    // Last step before the native part starts (it waits for setOkPermission()): resources updated if the app changed.
    private void startWithUpdatedResources() {
        if (!resourcesNeedUpdate()) {
            setOkPermission();
            return;
        }
        Toast.makeText(getContext(), "Updating jzIntvImGui resources, please wait...", Toast.LENGTH_SHORT).show();
        updateResourcesAndStart();
    }

    // In a thread: when all the resources are compared (first time, or if the fast way fails) it takes a few seconds.
    private void updateResourcesAndStart() {
        new Thread(new Runnable() {
            @Override
            public void run() {
                long start = System.currentTimeMillis();
                int copied;
                String compared;
                try {
                    int[] res = ResourcesState.update(ResourcesState.readApk(getApplicationInfo().sourceDir),
                            new File(getRootFolderForConfiguration()), new File(getFilesDir(), RESOURCES_STATE),
                            new ResourcesState.Updater() {
                                @Override
                                public int update(String path) {
                                    return updateResource(path);
                                }
                            });
                    copied = res[0];
                    compared = Integer.toString(res[1]);
                } catch (IOException e) {
                    Log.e(TAG, "Fast update of the resources failed: all of them are compared", e);
                    copied = updateResources("resources");
                    compared = "all";
                }
                Log.i(TAG, "Resources updated after an update of the app: " + copied + " files copied, " + compared
                        + " compared, " + (System.currentTimeMillis() - start) + " ms");
                markResourcesUpdated();
                if (replacedConfigs.isEmpty()) {
                    setOkPermission();
                } else {
                    tellReplacedConfigs();
                }
            }
        }).start();
    }

    // 3.0.1 (a map changed by hand, e.g. hackfile_android.cfg, was replaced by a new install without a word):
    // the files of resources/Configs (maps and palettes, the ones people change) that a new version of the app replaced
    // are listed in a message before the app starts; the old file of each one is next to it as <name>.bak (it was so
    // already, but nobody knew). The others (images, fonts...) are not listed.
    private final java.util.List<String> replacedConfigs = java.util.Collections.synchronizedList(new java.util.ArrayList<String>());

    private void tellReplacedConfigs() {
        final StringBuilder names = new StringBuilder();
        synchronized (replacedConfigs) {
            for (String name : replacedConfigs) {
                names.append("\n").append(name);
            }
            replacedConfigs.clear();
        }
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                new AlertDialog.Builder(MainActivity.this)
                        .setTitle("jzIntvImGui updated")
                        .setMessage("The new version of the app replaced these files of jzIntvImGui/resources/Configs:\n"
                                + names + "\n\nIf you had changed one of them, your file is next to it, with \".bak\" at "
                                + "the end of its name (\".bak2\", \".bak3\"... if there was one already). To keep a map "
                                + "of your own, give it a name of its own: the app "
                                + "never replaces it.")
                        .setCancelable(false)
                        .setPositiveButton("OK", new DialogInterface.OnClickListener() {
                            @Override
                            public void onClick(DialogInterface dialog, int which) {
                                setOkPermission();
                            }
                        })
                        .show();
            }
        });
    }

    // Copies the files of the APK folder 'path' that are missing or different in the configuration folder (all of
    // them are compared: used only when the fast way of ResourcesState fails).
    private int updateResources(String path) {
        int changed = 0;
        try {
            String[] list = getAssets().list(path);
            if (list != null && list.length > 0) {
                for (String file : list) {
                    changed += updateResources(path + "/" + file);
                }
                return changed;
            }
        } catch (IOException e) {
            Log.e(TAG, "Could not list the resources in " + path, e);
            return 0;
        }
        // A file (AssetManager lists no entries for it)
        return Math.max(updateResource(path), 0);
    }

    // Copies the resource 'path' of the APK if its file is missing or different: -1 = error, 0 = equal, 1 = copied
    private int updateResource(String path) {
        int changed = -1;
        try {
            File destination = new File(getRootFolderForConfiguration() + path);
            if (destination.exists() && sameAsAsset(path, destination)) {
                return 0;
            }
            if (destination.exists()) {
                final boolean config = path.startsWith("resources/Configs/");
                File backup = new File(destination.getPath() + ".bak");
                if (config) {
                    // 3.0.4: a map or a palette never loses an older backup: the first free name among .bak, .bak2,
                    // .bak3... Before, the next update that changed the same file deleted its .bak, which could be
                    // the file changed by hand
                    for (int n = 2; backup.exists(); n++) {
                        backup = new File(destination.getPath() + ".bak" + n);
                    }
                } else {
                    backup.delete();
                }
                if (destination.renameTo(backup) && config) {
                    replacedConfigs.add(destination.getName()); // told to the user before the start (3.0.1)
                }
            } else {
                destination.getParentFile().mkdirs();
            }
            FileOutputStream fos = new FileOutputStream(destination);
            boolean ok = copyFileFromAsset(path, fos);
            fos.close();
            changed = ok ? 1 : -1;
        } catch (IOException e) {
            Log.e(TAG, "Could not update the resource " + path, e);
        }
        return changed;
    }

    private boolean sameAsAsset(String assetName, File file) {
        if (file.length() == 0) {
            return false;
        }
        try (InputStream a = getAssets().open(assetName); InputStream f = new java.io.FileInputStream(file)) {
            byte[] bufA = new byte[65536];
            byte[] bufF = new byte[65536];
            while (true) {
                int lenA = readFully(a, bufA);
                int lenF = readFully(f, bufF);
                if (lenA != lenF) {
                    return false;
                }
                for (int i = 0; i < lenA; i++) {
                    if (bufA[i] != bufF[i]) {
                        return false;
                    }
                }
                if (lenA < bufA.length) {
                    return true;
                }
            }
        } catch (IOException e) {
            return false;
        }
    }

    // Reads until the buffer is full or the stream ends (InputStream.readNBytes() needs Android 13)
    private static int readFully(InputStream in, byte[] buf) throws IOException {
        int total = 0;
        while (total < buf.length) {
            int n = in.read(buf, total, buf.length - total);
            if (n < 0) {
                break;
            }
            total += n;
        }
        return total;
    }

    private void askUserToOverwrite() {
        final boolean[] res = {false};
        DialogInterface.OnClickListener dialogClickListener = new DialogInterface.OnClickListener() {
            @Override
            public void onClick(DialogInterface dialog, int which) {
                switch (which) {
                    case DialogInterface.BUTTON_POSITIVE:
                        // Overwrite: the old ini is kept as jzIntvImGui.ini.bak (before, it was lost)
                        File backup = new File(propertiesFile.getPath() + ".bak");
                        backup.delete();
                        propertiesFile.renameTo(backup);
                        handleForCopyAssets();
                        break;

                    case DialogInterface.BUTTON_NEGATIVE:
                        // Keep
                        startWithUpdatedResources();
                        break;
                }
            }
        };

        AlertDialog.Builder builder = new AlertDialog.Builder(this);
        // 3.0.1: English fixed (it was "A previous configuration were found... or mantain it?", button "Mantain")
        // 3.0.3: not cancelable: the Back key (or a touch outside) closed it without an answer, and the app waited for
        // ever on a black screen
        builder.setMessage("A previous configuration was found. Do you want to overwrite it or keep it?").setPositiveButton("Overwrite", dialogClickListener)
                .setNegativeButton("Keep", dialogClickListener).setCancelable(false).show();
    }

    private void onOkPermission(boolean askForOverwrite) {
        if (!propertiesFile.exists()) {
            handleForCopyAssets();
        } else {
            if (askForOverwrite) {
                askUserToOverwrite();
            } else {
                startWithUpdatedResources();
            }
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
            Log.v(TAG, "Permission: " + permissions[0] + "was " + grantResults[0]);
            onOkPermission(true);
        } else {
            showToastExitNoPermission();
        }
    }

    public boolean isStoragePermissionGranted() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return Environment.isExternalStorageManager();
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            if (checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE)
                    == PackageManager.PERMISSION_GRANTED) {
                Log.v(TAG, "Permission is granted");
                return true;
            }
        } else { //permission is automatically granted on sdk<23 upon installation
            Log.v(TAG, "Permission is granted");
            return true;
        }
        return false;
    }

    private void setPaths() {
        File[] tmp = getExternalFilesDirs(null);
        for (int i = 0; i < 2; i++) {
            if (tmp.length > i) {
                String[] splitted = tmp[i].getAbsolutePath().split("/");
                StringBuilder finalPath = new StringBuilder("");
                for (int j = 0; j < splitted.length; j++) {
                    if (splitted[j].equalsIgnoreCase("ANDROID")) {
                        break;
                    }
                    if (splitted[j].trim().length() > 0) {
                        finalPath.append("/").append(splitted[j]);
                    }
                }
                if (i == 0) {
                    internalSdFile = new File(finalPath.toString());
                    propertiesFile = new File(getRootFolderForConfiguration() + PROPERTY_FILE_NAME);
                } else {
                    externalSdFile = new File(finalPath.toString());
                }
            }
        }
    }

    // False if the copy failed (the file may be incomplete)
    private boolean copyFileFromAsset(String assetName, FileOutputStream fos) {
        Log.v(TAG, "Copying " + assetName + " to accessible locations");
        AssetManager assetManager = this.getAssets();
        try {
            InputStream ais = assetManager.open(assetName);
            final int BUFSZ = 8192;
            byte[] buffer = new byte[BUFSZ];
            int readlen = 0;
            do {
                readlen = ais.read(buffer, 0, BUFSZ);
                if (readlen < 0) {
                    break;
                }
                fos.write(buffer, 0, readlen);
            } while (readlen > 0);
            ais.close();
            return true;
        } catch (IOException e) {
            Log.e(TAG, "Could not open " + assetName + " from assets, that should not happen", e);
            return false;
        }
    }

    private void copyDefaultIni() {
        try {
            propertiesFile.getParentFile().mkdirs();
            FileOutputStream fos = new FileOutputStream(propertiesFile);
            copyFileFromAsset(DEFAULT_PROPERTY_FILE_NAME, fos);
            fos.close();
        } catch (IOException e) {
            Log.e(TAG, "Could not open " + DEFAULT_PROPERTY_FILE_NAME + " from assets, that should not happen", e);
        }
    }

    // Every rotation, but only when the rotation of the screen is not locked in the settings of the device (3.0.5:
    // FULL_USER; before, FULL_SENSOR followed the sensor also with the rotation locked)
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        super.setOrientationBis(w, h, resizable, hint);
        SDLActivity.mSingleton.setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_FULL_USER);
    }

    // No more onStop() that kills the process (android.os.Process.killProcess, from the first version with SDL 2.0.12):
    // when the app went in background (home, another app...) it was closed, and coming back it started again from
    // the list, the game lost. SDL 2.32 keeps the app alive: its main loop waits while the app is paused (the game
    // too: jzintv pauses it, FOCUS_LOST -> PAUSE_ON) and goes on when the app comes back.
    // But when the user really quits (SDL_main has returned and the activity is finishing) the process ends too: it
    // stayed alive, and opening the app again ran SDL_main again in the same process, with the native globals of the
    // run before (e.g. the ROM list was never loaded again: "No games found"). In background (Home, another app) the
    // activity is only stopped, not destroyed, so the game goes on as before.
    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (isFinishing()) {
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

    // Quits when the app can't go on (no permission): the native part may still wait for the permission, so the
    // process is ended at once, as the old onStop() did (calling onStop() no longer quits)
    private void exitApp() {
        android.os.Process.killProcess(android.os.Process.myPid());
    }

    protected String[] getLibraries() {
        // SDL2 >= 2.0.18 has hidapi inside libSDL2.so; SDL2_image is no longer used (images loaded with stb_image)
        return new String[]{
                "SDL2",
                // "SDL2_mixer",
                // "SDL2_net",
                // "SDL2_ttf",
                "jzIntvImGui"
        };
    }

    public String getRootFolderForConfiguration() {
        return internalSdFile.getAbsolutePath() + "/jzIntvImGui/";
    }

    public String getInternalSdPath() {
        return internalSdFile.getAbsolutePath();
    }

    public String getExternalSdPath() {
        return externalSdFile == null ? "" : externalSdFile.getAbsolutePath();
    }

    public String openUrl(String url) {
        Intent browserIntent = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
        startActivity(browserIntent);
        return "";
    }

    public String forceFullScreen() {
        // The LAYOUT_ flags are the ones of the full screen of SDL (SDLActivity, COMMAND_CHANGE_WINDOW_STYLE): the app draws
        // on the whole screen, also in the band of the camera hole (point 9 of the todo list: without them Android left that
        // band out and the game screen was not centered on the screen). The GUI stays out of it: handleScreenEdgesHook().
        // Also with the soft keyboard open: the navigation bar then goes over the GUI, but nothing moves (if the GUI moved,
        // the text field would move and the SDL2 backend of Dear ImGui would open the keyboard again, even after "back")
        int flags = View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN |
                View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
                View.INVISIBLE;                             // Nasconde status bar
        if (!isKeyboardShowing) {
            flags |= View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |  // Nasconde navigation bar
                    View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY;   // Nasconde automaticamente navigation bar
        }
        getWindow().getDecorView().setSystemUiVisibility(flags);
        return "";
    }

    public String emulationStart() {
        forceFullScreen();
        return "";
    }

    public String emulationEnd() {
        if (hardware_keyboard_available) {
            enableTextInputForPhysicalKeyboard();
        }
        return "";
    }

    // Custom toast management, if needed
    private String toastMsg;
    private Handler toastHandler;
    private Runnable toastRunnable = new Runnable() {
        @Override
        public void run() {
            Toast.makeText(getContext(), toastMsg, Toast.LENGTH_LONG).show();
        }
    };

    public String showToast(String message) {
        toastMsg = message;
        toastHandler.post(toastRunnable);
        return "";
    }

    private void waitForSoftKeyb() {
        Handler handler = new Handler();
        handler.postDelayed(new Runnable() {
            @Override
            public void run() {
                wait_for_change_configuration = false;
            }
        }, 1000);
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        if (isKeyboardShowing) {
            wait_for_change_configuration = true;
            waitForSoftKeyb();
        }
    }

    public native String initApplicationNative();

    public native String setOkPermission();

    public native String setClosedSoftKeyboard();

    public native String enableTextInputForPhysicalKeyboard();

    public native String disableTextInputForPhysicalKeyboard();

    public native String setScreenEdges(int holeLeft, int holeTop, int holeRight, int holeBottom,
                                        int cornerLeft, int cornerTop, int cornerRight, int cornerBottom,
                                        int holeTopFrom, int holeTopTo);
}
