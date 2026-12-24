# Android portable mods

Use the same `.tanukimod` package on desktop and Android. In Android Files or a
chat/file manager, open/share the file with Tanuki C Preview. The app receives a
single granted `content://` URI through the system NativeActivity. File
managers may label the package `application/x-tanukimod` or generic
`application/octet-stream`. Apps that hide unknown file types or do not grant
URI access may require saving the package in Files first.

Tanuki reads up to 4 MiB and checks the portable archive magic/version. The
native confirmation screen must be explicitly tapped **Install**. Cancel or
Back discards the pending bytes. The common importer validates the archive,
checks the ModC API/content/size/dependencies, compiles the declarative mod, and
installs its entry into the private `mods` directory. No external-storage
permission, custom Java activity, DEX, interpreter, or executable code loader
is needed. Mods are discovered after built-in mods on the next launch. Enter a
new world to see newly imported world content; installation does not overwrite
an existing save.

Android uses a fresh NativeActivity for the open/share Intent so it can obtain
that initial URI without overriding Java onNewIntent. A previous in-process
instance saves through the normal lifecycle and is closed before the new
instance starts, preventing concurrent use of global renderer/mesh caches.
The normal launcher simply opens the game.

Validation here: API 26 ARM64 NDK C syntax compile and Android SDK 35 resource
link with exported content-URI intent filters and `hasCode=false`. Actual
file-manager chooser behaviour and URI permissions still need testing on a
physical Android device.
