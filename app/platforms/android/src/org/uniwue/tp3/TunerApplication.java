/*****************************************************************************
 * Copyright 2016 Haye Hinrichsen, Christoph Wick
 *
 * This file is part of Entropy Piano Tuner.
 *
 * Entropy Piano Tuner is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * Entropy Piano Tuner is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * Entropy Piano Tuner. If not, see http://www.gnu.org/licenses/.
 *****************************************************************************/

package org.uniwue.tp3;

import android.content.Intent;
import java.io.File;
import java.io.InputStream;
import java.io.FileOutputStream;
import android.os.Bundle;
import android.net.Uri;
import android.util.Log;
import android.view.WindowManager;
import android.database.Cursor;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.app.ActivityManager;
import android.app.ActivityManager.MemoryInfo;
import android.app.Activity;

import org.qtproject.qt.android.bindings.QtActivity;
import androidx.core.content.FileProvider;

/**
 * Custom activity
 */
public class TunerApplication extends QtActivity {
    private String mFileToOpen = "";
    private boolean  mFileToOpenCached = false;

    static private TunerApplication mApplication;

    public TunerApplication() {
        super();
        mApplication = this;
    }

    static TunerApplication getInstance() {
        return mApplication;
    }

    void mainWindowInitialized() {
        parseIntent(getIntent());
    }

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // keep screen on
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    @Override
    public void onDestroy() {
        super.onDestroy();
    }


    @Override
    public void onResume() {
        super.onResume();
    }

    @Override
    public void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        parseIntent(intent);
    }

    // Provider of the files in the storage of the device
    private static final String STORAGE_AUTHORITY = "com.android.externalstorage.documents";
    private static final String KEY_LAST_DOCUMENT = "lastDocument";

    private static boolean isFileDialog(Intent intent) {
        return intent != null && (Intent.ACTION_OPEN_DOCUMENT.equals(intent.getAction())
                || Intent.ACTION_CREATE_DOCUMENT.equals(intent.getAction()));
    }

    // Let the file dialog start in the folder used last, at first in "Documents".
    // Otherwise Android shows the recently used files, which are mostly photos.
    @Override
    public void startActivityForResult(Intent intent, int requestCode, Bundle options) {
        if (isFileDialog(intent)) {
            String last = getPreferences(MODE_PRIVATE).getString(KEY_LAST_DOCUMENT, null);
            Uri start = last != null
                    ? Uri.parse(last)
                    : DocumentsContract.buildDocumentUri(STORAGE_AUTHORITY, "primary:Documents");
            intent.putExtra(DocumentsContract.EXTRA_INITIAL_URI, start);
        } else if (intent != null && Intent.ACTION_OPEN_DOCUMENT_TREE.equals(intent.getAction())) {
            // suggest the folder for the piano files
            intent.putExtra(DocumentsContract.EXTRA_INITIAL_URI,
                    DocumentsContract.buildDocumentUri(STORAGE_AUTHORITY, DocumentFolder.suggest()));
        }
        super.startActivityForResult(intent, requestCode, options);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        Uri uri = data != null ? data.getData() : null;
        if (resultCode == Activity.RESULT_OK && uri != null && DocumentsContract.isTreeUri(uri)
                && !DocumentsContract.isDocumentUri(this, uri)) {
            DocumentFolder.use(this, uri);
        } else if (resultCode == Activity.RESULT_OK && uri != null
                && STORAGE_AUTHORITY.equals(uri.getAuthority())) {
            getPreferences(MODE_PRIVATE).edit()
                    .putString(KEY_LAST_DOCUMENT, uri.toString()).apply();
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    public String getFileToOpen() {
        return mFileToOpen;
    }
    public boolean getFileToOpenCached() {return mFileToOpenCached;}

    public void shareFile(String title, String path)
    {
        Intent share = new Intent(Intent.ACTION_SEND);
        // xml data (prefer application/xml over text/xml
        share.setType("application/xml");
        share.setAction(Intent.ACTION_SEND);
        // other apps may only read the file through a content address
        Uri uri = path.startsWith("content:")
                ? Uri.parse(path)
                : FileProvider.getUriForFile(this, getPackageName() + ".qtprovider", new File(path));
        share.putExtra(Intent.EXTRA_STREAM, uri);
        share.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);

        this.startActivity(Intent.createChooser(share, title));
    }

    // Files in the chosen folder, see DocumentFolder
    public String listFiles(String ending) { return DocumentFolder.list(this, ending); }
    public String createFile(String name) { return DocumentFolder.create(this, name); }
    public boolean deleteFile(String file) { return DocumentFolder.delete(this, file); }

    public long getPhysicalMemoryInB()
    {
        MemoryInfo mi = new MemoryInfo();
        ActivityManager activityManager = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        activityManager.getMemoryInfo(mi);
        return mi.totalMem;
    }



    public static native void java_openFile(String s, boolean cached);

    private void parseIntent(Intent intent) {
        if (intent != null) {
            String action = intent.getAction();
            if (!Intent.ACTION_VIEW.equals(action)) {
                return;
            }

            Uri uri = intent.getData();
            if (uri == null || uri.getScheme() == null) {
                return;
            }

            if (uri.getScheme().equals("file")) {
                mFileToOpen = uri.getPath();
                mFileToOpenCached = false;
            } else if (uri.getScheme().equals("content")) {
                // The other app hands over a stream, copy it into the cache folder
                File target = new File(getCacheDir(), getDisplayName(uri));
                try (InputStream in = getContentResolver().openInputStream(uri);
                     FileOutputStream out = new FileOutputStream(target)) {
                    byte[] buffer = new byte[8192];
                    int length;
                    while ((length = in.read(buffer)) > 0) {
                        out.write(buffer, 0, length);
                    }
                } catch (Exception e) {
                    Log.e("EntropyTuner", "Cannot read the file of the other app", e);
                    return;
                }
                mFileToOpen = target.getAbsolutePath();
                mFileToOpenCached = true;
            } else {
                return;
            }

            try {
                java_openFile(mFileToOpen, mFileToOpenCached);
            } catch (Exception e) {
                e.printStackTrace();
            }
        }
    }

    // Name of the file behind a content address, without any folder
    private String getDisplayName(Uri uri) {
        String name = null;
        try (Cursor cursor = getContentResolver().query(
                uri, new String[]{OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                name = cursor.getString(0);
            }
        } catch (Exception e) {
            Log.w("EntropyTuner", "Cannot read the file name", e);
        }
        return (name == null || name.isEmpty()) ? "shared.ept" : new File(name).getName();
    }
}
