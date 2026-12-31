/*****************************************************************************
 * Copyright 2026 Walter Müllner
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

import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.UriPermission;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;

import java.io.File;
import java.util.Locale;

/**
 * Folder with the piano files.
 *
 * Since Android 11 an app can only read a folder like "Documents" if the user has
 * chosen it once in the system dialog. This permission is kept until the app is
 * uninstalled. With it, the app can list, create and delete files on its own.
 */
public class DocumentFolder {
    private static final String TAG = "EntropyTuner";
    private static final String PREFERENCES = "documentFolder";
    private static final String KEY_FOLDER = "folder";

    private static SharedPreferences preferences(Context context) {
        return context.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE);
    }

    /**
     * Create the folder "EntropyTuner" within "Documents". An app may do this without
     * any permission, but it would only see its own files there and no copied files.
     * @return document id of the folder, "Documents" itself if it cannot be created
     */
    static String suggest() {
        File folder = new File(Environment.getExternalStoragePublicDirectory(
                Environment.DIRECTORY_DOCUMENTS), "EntropyTuner");
        boolean exists = false;
        try {
            exists = folder.isDirectory() || folder.mkdirs();
        } catch (Exception e) {
            Log.w(TAG, "The folder cannot be created", e);
        }
        return "primary:Documents" + (exists ? "/EntropyTuner" : "");
    }

    /** Keep the permission for a folder which has just been chosen and use it from now on. */
    static void use(Context context, Uri folder) {
        try {
            context.getContentResolver().takePersistableUriPermission(folder,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            preferences(context).edit().putString(KEY_FOLDER, folder.toString()).apply();
        } catch (Exception e) {
            Log.w(TAG, "The folder cannot be used permanently", e);
        }
    }

    /** Address of the folder or null if there is none or its permission is gone. */
    private static Uri folder(Context context) {
        String saved = preferences(context).getString(KEY_FOLDER, null);
        if (saved == null) return null;
        Uri folder = Uri.parse(saved);
        for (UriPermission p : context.getContentResolver().getPersistedUriPermissions()) {
            if (p.getUri().equals(folder) && p.isReadPermission() && p.isWritePermission()) {
                return folder;
            }
        }
        return null;
    }

    private static Uri documentOf(Uri folder) {
        return DocumentsContract.buildDocumentUriUsingTree(
                folder, DocumentsContract.getTreeDocumentId(folder));
    }

    /**
     * Files with the given ending, one request for the whole folder.
     * @return name of the folder, then name and address of each file, separated by
     *         line feeds. Empty if no folder can be used.
     */
    static String list(Context context, String ending) {
        Uri folder = folder(context);
        if (folder == null) return "";
        ContentResolver resolver = context.getContentResolver();
        StringBuilder result = new StringBuilder();
        try (Cursor c = resolver.query(documentOf(folder),
                new String[]{Document.COLUMN_DISPLAY_NAME}, null, null, null)) {
            if (c == null || !c.moveToFirst()) return "";
            result.append(c.getString(0));
        } catch (Exception e) {
            Log.w(TAG, "The folder does not exist any more", e);
            return "";
        }
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(
                folder, DocumentsContract.getTreeDocumentId(folder));
        try (Cursor c = resolver.query(children, new String[]{Document.COLUMN_DOCUMENT_ID,
                Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE}, null, null, null)) {
            while (c != null && c.moveToNext()) {
                String name = c.getString(1);
                if (name == null || name.indexOf('\n') >= 0
                        || Document.MIME_TYPE_DIR.equals(c.getString(2))
                        || !name.toLowerCase(Locale.ROOT).endsWith(ending)) {
                    continue;
                }
                result.append('\n').append(name).append('\n').append(
                        DocumentsContract.buildDocumentUriUsingTree(folder, c.getString(0)));
            }
        } catch (Exception e) {
            Log.w(TAG, "The folder cannot be listed", e);
            return "";
        }
        return result.toString();
    }

    /** Create an empty file. Returns its address, empty if this was not possible. */
    static String create(Context context, String name) {
        try {
            Uri file = DocumentsContract.createDocument(context.getContentResolver(),
                    documentOf(folder(context)), "application/octet-stream", name);
            return file == null ? "" : file.toString();
        } catch (Exception e) {
            Log.w(TAG, "The file cannot be created", e);
            return "";
        }
    }

    static boolean delete(Context context, String file) {
        try {
            return DocumentsContract.deleteDocument(context.getContentResolver(), Uri.parse(file));
        } catch (Exception e) {
            Log.w(TAG, "The file cannot be deleted", e);
            return false;
        }
    }
}
