package org.jet2set.jet2;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.graphics.Point;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Path;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;
import android.webkit.MimeTypeMap;
import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.LinkedList;

// The mods folder in the system's Files app and in other apps' open and save dialogs. A document's id is its path from
// the app's folder: mods, mods/skins/Beat/2.png.
public class ModsProvider extends DocumentsProvider {
    static final String AUTHORITY = "org.jet2set.jet2.mods", ROOT = "mods";
    private static final String[] ROOT_COLUMNS = { Root.COLUMN_ROOT_ID, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_TITLE, Root.COLUMN_ICON, Root.COLUMN_FLAGS };
    private static final String[] COLUMNS = { Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE,
        Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED, Document.COLUMN_FLAGS };

    private static File home(Context context) {
        File home = context.getExternalFilesDir(null);
        return home == null ? context.getFilesDir() : home;
    }

    static String idOf(Context context, File file) {
        return file.getPath().substring(home(context).getPath().length() + 1);
    }

    private File file(String id) throws FileNotFoundException {
        File file = new File(home(getContext()), id);
        try {
            String root = new File(home(getContext()), ROOT).getCanonicalPath(), path = file.getCanonicalPath();
            if (!path.equals(root) && !path.startsWith(root + "/")) throw new FileNotFoundException(id);
        } catch (IOException e) {
            throw new FileNotFoundException(id);
        }
        if (id.equals(ROOT)) file.mkdirs();
        if (!file.exists()) throw new FileNotFoundException(id);
        return file;
    }

    private static String typeOf(File file) {
        if (file.isDirectory()) return Document.MIME_TYPE_DIR;
        String name = file.getName();
        String type = MimeTypeMap.getSingleton().getMimeTypeFromExtension(name.substring(name.lastIndexOf('.') + 1).toLowerCase());
        return type == null ? "application/octet-stream" : type;
    }

    private void row(MatrixCursor to, String id, File file) {
        String type = typeOf(file);
        int flags = file.isDirectory() ? Document.FLAG_DIR_SUPPORTS_CREATE : Document.FLAG_SUPPORTS_WRITE;
        if (!id.equals(ROOT)) flags |= Document.FLAG_SUPPORTS_DELETE | Document.FLAG_SUPPORTS_RENAME;
        if (type.startsWith("image/")) flags |= Document.FLAG_SUPPORTS_THUMBNAIL;
        to.newRow().add(Document.COLUMN_DOCUMENT_ID, id).add(Document.COLUMN_DISPLAY_NAME, id.equals(ROOT) ? "Jet2 mods" : file.getName())
            .add(Document.COLUMN_MIME_TYPE, type).add(Document.COLUMN_SIZE, file.length()).add(Document.COLUMN_LAST_MODIFIED, file.lastModified())
            .add(Document.COLUMN_FLAGS, flags);
    }

    private void changed(String folder) {
        getContext().getContentResolver().notifyChange(DocumentsContract.buildChildDocumentsUri(AUTHORITY, folder), null);
    }

    private static String parent(String id) {
        return id.substring(0, id.lastIndexOf('/'));
    }

    // A file of that name that is not there yet: Beat.dat, Beat (1).dat
    private static File free(File folder, String name) {
        name = name.replaceAll("[/\\\\:*?\"<>|]", "_");
        File file = new File(folder, name);
        int dot = name.lastIndexOf('.');
        for (int i = 1; file.exists(); i++)
            file = new File(folder, dot > 0 ? name.substring(0, dot) + " (" + i + ")" + name.substring(dot) : name + " (" + i + ")");
        return file;
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Cursor queryRoots(String[] columns) {
        MatrixCursor roots = new MatrixCursor(columns == null ? ROOT_COLUMNS : columns);
        roots.newRow().add(Root.COLUMN_ROOT_ID, ROOT).add(Root.COLUMN_DOCUMENT_ID, ROOT).add(Root.COLUMN_TITLE, "Jet2 mods")
            .add(Root.COLUMN_ICON, getContext().getApplicationInfo().icon).add(Root.COLUMN_FLAGS, Root.FLAG_SUPPORTS_CREATE | Root.FLAG_SUPPORTS_IS_CHILD | Root.FLAG_LOCAL_ONLY);
        return roots;
    }

    @Override
    public Cursor queryDocument(String id, String[] columns) throws FileNotFoundException {
        MatrixCursor found = new MatrixCursor(columns == null ? COLUMNS : columns);
        row(found, id, file(id));
        return found;
    }

    @Override
    public Cursor queryChildDocuments(String id, String[] columns, String order) throws FileNotFoundException {
        MatrixCursor found = new MatrixCursor(columns == null ? COLUMNS : columns);
        File[] files = file(id).listFiles();
        if (files != null)
            for (File file : files)
                if (!file.getName().startsWith(".")) row(found, id + "/" + file.getName(), file);
        found.setNotificationUri(getContext().getContentResolver(), DocumentsContract.buildChildDocumentsUri(AUTHORITY, id));
        return found;
    }

    @Override
    public boolean isChildDocument(String folder, String id) {
        return id.startsWith(folder + "/");
    }

    // The folders down to a document, which the Files app opens it by
    @Override
    public Path findDocumentPath(String from, String id) throws FileNotFoundException {
        String top = from == null ? ROOT : from;
        if (!id.equals(top) && !isChildDocument(top, id)) throw new FileNotFoundException(id);
        LinkedList<String> path = new LinkedList<>();
        for (String at = id; !at.equals(top); at = parent(at)) path.addFirst(at);
        path.addFirst(top);
        return new Path(from == null ? ROOT : null, path);
    }

    @Override
    public ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal signal) throws FileNotFoundException {
        return ParcelFileDescriptor.open(file(id), ParcelFileDescriptor.parseMode(mode));
    }

    @Override
    public AssetFileDescriptor openDocumentThumbnail(String id, Point size, CancellationSignal signal) throws FileNotFoundException {
        return new AssetFileDescriptor(openDocument(id, "r", signal), 0, AssetFileDescriptor.UNKNOWN_LENGTH);
    }

    @Override
    public String createDocument(String folder, String type, String name) throws FileNotFoundException {
        File made = free(file(folder), name);
        try {
            if (!(Document.MIME_TYPE_DIR.equals(type) ? made.mkdir() : made.createNewFile())) throw new FileNotFoundException(name);
        } catch (IOException e) {
            throw new FileNotFoundException(name + ": " + e.getMessage());
        }
        changed(folder);
        return folder + "/" + made.getName();
    }

    @Override
    public String renameDocument(String id, String name) throws FileNotFoundException {
        File from = file(id), to = free(from.getParentFile(), name);
        if (id.equals(ROOT) || !from.renameTo(to)) throw new FileNotFoundException(id);
        changed(parent(id));
        return parent(id) + "/" + to.getName();
    }

    @Override
    public void deleteDocument(String id) throws FileNotFoundException {
        if (id.equals(ROOT) || !delete(file(id))) throw new FileNotFoundException(id);
        changed(parent(id));
    }

    private static boolean delete(File file) {
        File[] files = file.listFiles();
        if (files != null)
            for (File inside : files) delete(inside);
        return file.delete();
    }
}
