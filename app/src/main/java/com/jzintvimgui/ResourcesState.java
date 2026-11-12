package com.jzintvimgui;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Enumeration;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

// Fast update of the resources after an update of the app (2026-11-13). Before, the first start of every new APK
// compared all the ~710 resources with the files of the configuration folder: ~6-10 s of black screen, spent opening,
// closing and checking the files of /sdcard one by one (measured on Android). Now only the resources that may differ
// go through that comparison (MainActivity.updateResource, unchanged):
// - the ones that are new or changed in the APK: the zip index of the APK gives CRC32 and size of every entry without
//   reading it, and the state file keeps the ones of the last APK applied;
// - the ones whose file is missing, empty or changed (size or date) since it was last found equal to the resource.
// Same result as comparing all of them. Without a state file (first time) all are compared, once.
final class ResourcesState {
    private static final String PREFIX = "assets/";
    private static final String FOLDER = "resources/";

    interface Updater {
        // Compares the resource with its file and copies it if different: -1 = error, 0 = equal, 1 = copied
        int update(String path);
    }

    private ResourcesState() {
    }

    // The resources in the APK, from its zip index (no content is read): path ("resources/...") -> "crc size"
    static Map<String, String> readApk(String apkPath) throws IOException {
        Map<String, String> res = new HashMap<>();
        ZipFile zip = new ZipFile(apkPath);
        try {
            Enumeration<? extends ZipEntry> entries = zip.entries();
            while (entries.hasMoreElements()) {
                ZipEntry entry = entries.nextElement();
                String name = entry.getName();
                if (!entry.isDirectory() && name.startsWith(PREFIX + FOLDER)) {
                    res.put(name.substring(PREFIX.length()), Long.toHexString(entry.getCrc()) + " " + entry.getSize());
                }
            }
        } finally {
            zip.close();
        }
        return res;
    }

    // The state file: one line per resource, "crc size<TAB>file size<TAB>file date<TAB>path". Missing or damaged
    // lines are just not known (that resource is compared).
    static Map<String, String[]> load(File state) {
        Map<String, String[]> res = new HashMap<>();
        if (!state.exists()) {
            return res;
        }
        try {
            BufferedReader in = new BufferedReader(new InputStreamReader(new FileInputStream(state), StandardCharsets.UTF_8));
            try {
                String line;
                while ((line = in.readLine()) != null) {
                    String[] fields = line.split("\t", 4);
                    if (fields.length == 4) {
                        res.put(fields[3], fields);
                    }
                }
            } finally {
                in.close();
            }
        } catch (IOException e) {
            res.clear();
        }
        return res;
    }

    // Updates the resources of 'apk' in the folder 'root' and writes the new state. Returns {copied, compared}.
    static int[] update(Map<String, String> apk, File root, File state, Updater updater) throws IOException {
        Map<String, String[]> known = load(state);
        List<String> paths = new ArrayList<>(apk.keySet());
        Collections.sort(paths);
        StringBuilder out = new StringBuilder();
        int copied = 0;
        int compared = 0;
        for (String path : paths) {
            String signature = apk.get(path);
            File file = new File(root, path);
            long length = file.length(); // 0 if the file is missing
            long modified = file.lastModified();
            String[] last = known.get(path);
            if (last == null || !last[0].equals(signature) || length == 0
                    || !last[1].equals(Long.toString(length)) || !last[2].equals(Long.toString(modified))) {
                compared++;
                int res = updater.update(path);
                if (res < 0) {
                    continue; // not in the new state: compared again next time
                }
                copied += res;
                length = file.length();
                modified = file.lastModified();
            }
            out.append(signature).append('\t').append(length).append('\t').append(modified).append('\t').append(path).append('\n');
        }
        // Written aside and then renamed: a state cut in half is never read
        File tmp = new File(state.getPath() + ".tmp");
        Writer w = new OutputStreamWriter(new FileOutputStream(tmp), StandardCharsets.UTF_8);
        try {
            w.write(out.toString());
        } finally {
            w.close();
        }
        if (!tmp.renameTo(state)) {
            throw new IOException("Could not rename " + tmp + " to " + state);
        }
        return new int[]{copied, compared};
    }
}
