---
name: icon-design-and-registry
description: Audit and propagate Qt application icons across windows, executables, and taskbars, design matching document icons for supported file extensions, and configure Windows Registry file associations. Use when setting up Qt app icons globally, designing file-type icons, or registering custom file extensions on Windows.
---

# Qt App Brand

A reusable workflow for auditing or designing Qt application and file-type icons, applying them across all application surfaces (windows, dialogs, taskbar, Windows executable), and configuring Windows Registry file associations.

## When to Use

- Propagating a `MainWindow` icon to all dialogs, child windows, taskbar previews, and the Windows `.exe` binary.
- Designing matching multi-resolution `.ico` document icons for file types opened by a Qt application.
- Registering custom file extensions and command-line file opening (`"%1"`) in the Windows Registry.

## Core Interaction Rule: Cross-Question Before Generating Missing Assets

Never blindly invent missing brand assets or file extensions. Inspect the workspace first, and pause to ask concise, targeted questions whenever key inputs are absent:

1. **No Existing App Icon Found:** If no icon is assigned to `MainWindow` or found in the project's asset directories, stop and ask the user for:
   - Core app purpose or theme (e.g., 3D modeling tool, code editor, media player).
   - Preferred visual style (e.g., flat minimalist, geometric, 3D/fluent, monochrome) and 2 to 3 brand colors.
2. **No Supported File Extensions Found:** If the codebase does not clearly define custom or supported file extensions in file dialogs, argument parsers, or project constants, stop and ask the user:
   - Which file extension(s) the app should open and associate (e.g., `.myproj`, `.json`).
   - Whether each extension needs a distinct badge color or should share a unified document theme.

Only proceed to icon generation and registry creation once these ambiguities are resolved.

## Steps

### 1. Audit & Propagate the Application Icon Globally

- **Locate or Create the Master Icon:**
  - Check `.ui` files, `.qrc` resources, `setWindowIcon(...)` calls, and asset folders for an existing `MainWindow` icon.
  - If missing, ask the user using the Cross-Question rule above, then generate a clean master icon and pack it into a multi-resolution Windows `.ico` (`16x16`, `24x24`, `32x32`, `48x48`, `64x64`, `128x128`, `256x256`) using Python (`Pillow`) or ImageMagick.
  - If an existing `.png` or `.svg` is found, convert and pack it into a multi-resolution `.ico` file.
- **Apply Globally in Qt Runtime:**
  - Set `QGuiApplication::setWindowIcon(QIcon(":/..."))` (or `app.setWindowIcon(...)` in Python Qt) in `main` before instantiating any windows so dialogs, message boxes, child windows, and taskbar previews inherit it.
- **Embed in Windows Executable & Taskbar:**
  - **C++ (CMake / qmake):** Create or update a `.rc` resource file (`IDI_ICON1 ICON "path/to/app.ico"`) and wire it into `CMakeLists.txt` (`WIN32_EXECUTABLE`) or `.pro` (`RC_ICONS`).
  - **Python (PyInstaller / Nuitka / cx_Freeze):** Update the build spec or CLI flags with `--icon=path/to/app.ico` and call Windows `SetCurrentProcessExplicitAppUserModelID` in `main` before `QApplication` initialization so the taskbar groups and pins the icon accurately.

### 2. Design & Generate Custom File-Type Icons

- **Identify File Types:**
  - Scan file dialogs, CLI parsers, and file-open handlers for supported extensions. If none exist in code, ask the user using the Cross-Question rule above.
- **Generate Cohesive `.ico` Assets:**
  - Programmatically generate a multi-resolution `.ico` (`16x16` through `256x256`) for each supported extension:
    - Use a clean Windows 11-style folded-corner document base.
    - Place the application's core logo/icon centered on the document.
    - Render a high-contrast extension badge pill near the bottom (e.g., `.EXT`) using colors sampled from the app icon palette (or user-specified colors).
  - Save the `.ico` files in the project's resource directory and register them in `.qrc` if used.

### 3. Configure Windows Registry File Associations & Startup File Handling

- **Verify Command-Line File Opening:**
  - Ensure `main` inspects `QCoreApplication::arguments()` (or `sys.argv`) on startup so double-clicking an associated file in Windows Explorer passes `"%1"` directly to the app's file-open handler.
  - If single-instance IPC exists, forward file open arguments to the running instance.
- **Generate User-Scope Registry Scripts (`HKEY_CURRENT_USER\Software\Classes`):**
  - Create `register_file_types.reg`, `unregister_file_types.reg`, and an automation script (`register_file_types.ps1` or `.bat`) that registers:
    1. A versioned `ProgID` per extension (e.g., `<AppName>.<Ext>File.1`) with a human-readable file description.
    2. `DefaultIcon` pointing to the corresponding file `.ico` path.
    3. `shell\open\command` pointing to `"<PathToAppExecutable>" "%1"`.
    4. Extension keys under `HKEY_CURRENT_USER\Software\Classes\.<ext>` pointing to the `ProgID` and `OpenWithProgids`.
  - Invoke `SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL)` in the registration script so Windows Explorer immediately updates file icons without restarting Explorer.
  - If an installer script exists in the workspace (Inno Setup `.iss`, WiX `.wxs`, NSIS `.nsi`), add the matching registry entries there as well.

### 4. Verification Summary

- Output a concise summary listing all modified or created files, plus the exact commands to rebuild the executable and apply the Windows Registry association.

## Gotchas

- **Single-Size `.ico` Files Look Blurry:** Windows Explorer and the taskbar scale icons dynamically across DPI settings. Always pack all 7 standard sizes (`16` to `256` px) into every `.ico` file.
- **Taskbar Grouping Mismatch in Python Qt:** Without `SetCurrentProcessExplicitAppUserModelID`, Windows groups Python Qt apps under the generic Python interpreter icon instead of the custom `.ico`.
- **Stale Explorer Icon Cache:** Modifying registry keys alone will not update existing file icons in Explorer until `SHChangeNotify` with `SHCNE_ASSOCCHANGED` is triggered.
