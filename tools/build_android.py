#!/usr/bin/env python3
"""The Android app: build/OpenCiv2.apk, from the portable build's C
(tools/build_port.py module c: build/wasm/c) and src/host, with SDL2 for
Android, the game's data (data/native) as the APK's assets, copied to the
app's own storage at its first start (src/host/android.c).  No Gradle: the
NDK's clang, javac, and the SDK's build tools (aapt2, d8, zipalign,
apksigner) directly.

Needs, in tools/toolchain/android (tools/fetch-toolchain.sh android): the
NDK (android-ndk-r27c), the build tools 35.0.1 (android-15: its d8; 34's fails on SDL's classes), the platform 34
(android-34: android.jar), SDL2's source (SDL2-2.30.9); a JDK (javac,
keytool); cmake.  The APK is signed with a debug key made once in
build/android/debug.keystore (KEYSTORE, KEY_ALIAS, KEY_PASS: another).

Environment: ABIS (default arm64-v8a; e.g. "arm64-v8a x86_64": x86_64 for
an emulator), JOBS, VERSION_CODE, VERSION_NAME.
"""
import concurrent.futures
import glob
import os
import shutil
import subprocess
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths  # noqa: E402
import build_port  # noqa: E402

ROOT = paths.ROOT
TC = os.path.join(ROOT, 'tools', 'toolchain', 'android')
NDK = os.path.join(TC, 'android-ndk-r27c')
BUILD_TOOLS = os.path.join(TC, 'android-15')
ANDROID_JAR = os.path.join(TC, 'android-34', 'android.jar')
SDL = os.path.join(TC, 'SDL2-2.30.9')
OUT = os.path.join(ROOT, 'build', 'android')
API = 24            # Android 7.0: the oldest the app runs on
PACKAGE = 'org.openciv2.game'
TRIPLES = {'arm64-v8a': 'aarch64-linux-android', 'x86_64': 'x86_64-linux-android',
           'armeabi-v7a': 'armv7a-linux-androideabi'}


def run(cmd, **kw):
    print(' '.join(cmd) if len(cmd) < 12 else ' '.join(cmd[:10]) + ' ...', flush=True)
    subprocess.run(cmd, check=True, **kw)


def clang():
    return os.path.join(NDK, 'toolchains', 'llvm', 'prebuilt', 'linux-x86_64', 'bin', 'clang')


def sdl_lib(abi):
    """SDL2 for abi: build/android/sdl-ABI/libSDL2.so (cmake with the NDK's toolchain file)."""
    b = os.path.join(OUT, 'sdl-' + abi)
    so = os.path.join(b, 'libSDL2.so')
    if not os.path.exists(so):
        run(['cmake', '-S', SDL, '-B', b, '-DCMAKE_TOOLCHAIN_FILE=' + os.path.join(NDK, 'build', 'cmake',
                                                                               'android.toolchain.cmake'),
             '-DANDROID_ABI=' + abi, '-DANDROID_PLATFORM=android-%d' % API, '-DCMAKE_BUILD_TYPE=Release',
             '-DSDL_SHARED=ON', '-DSDL_STATIC=OFF', '-DSDL_TEST=OFF', '-DSDL_HIDAPI=OFF'])
        run(['cmake', '--build', b, '-j', os.environ.get('JOBS', '2')])
    inc = [os.path.join(SDL, 'include')] + glob.glob(os.path.join(b, 'include-config-*', 'SDL2')) + \
        glob.glob(os.path.join(b, 'include', 'SDL2'))
    return so, inc


def game_lib(abi, sdl_so, sdl_inc):
    """libmain.so for abi: the game's C and the host (port_main.c's main is SDL_main there)."""
    cc = [clang(), '--target=%s%d' % (TRIPLES[abi], API)]
    obj = os.path.join(OUT, 'obj-' + abi)
    os.makedirs(obj, exist_ok=True)
    gen, rt, host, third, third_inc = build_port.sources(False, False, android=True)
    base = ['-fPIC', '-DANDROID']
    jobs = [(s, ['-O2', '-fno-strict-aliasing', '-w'] + base) for s in gen + rt] + \
           [(s, ['-std=gnu17', '-O2', '-w'] + base + third_inc) for s in third] + \
           [(s, ['-O2', '-Wall', '-Werror=implicit-function-declaration'] + base +
             ['-I' + d for d in sdl_inc] + third_inc) for s in host]
    header = os.path.join(build_port.CDIR, 'civ2_wasm.h')

    def compile_one(job):
        src, flags = job
        o = os.path.join(obj, os.path.basename(src) + '.o')
        deps = [src, header] + (glob.glob(os.path.join(ROOT, 'src', 'host', '*.h')) if src in host else [])
        if not os.path.exists(o) or os.path.getmtime(o) < max(os.path.getmtime(d) for d in deps):
            subprocess.run(cc + ['-c', '-o', o, src, '-I', build_port.CDIR, '-I', os.path.join(ROOT, 'src', 'host')] +
                           flags, check=True)
        return o
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get('JOBS', '2'))) as ex:
        objs = list(ex.map(compile_one, jobs))
    so = os.path.join(OUT, 'libmain-%s.so' % abi)
    run(cc + ['-shared', '-o', so, '-Wl,--no-undefined', '-Wl,-z,max-page-size=16384'] + objs +
        [sdl_so, '-llog', '-landroid', '-lm'])
    return so


def java_dex():
    """classes.dex: SDL's Java activity and the app's own (OpenCiv2Activity)."""
    src = os.path.join(OUT, 'java')
    shutil.rmtree(src, ignore_errors=True)
    shutil.copytree(os.path.join(SDL, 'android-project', 'app', 'src', 'main', 'java'), src)
    own = os.path.join(src, *PACKAGE.split('.'))
    os.makedirs(own, exist_ok=True)
    open(os.path.join(own, 'OpenCiv2Activity.java'), 'w').write(
        'package %s;\n\nimport org.libsdl.app.SDLActivity;\n\n'
        '/* SDL\'s activity with the game: libSDL2.so, then libmain.so (its SDL_main). */\n'
        'public class OpenCiv2Activity extends SDLActivity {\n'
        '    @Override\n'
        '    protected String[] getLibraries() {\n'
        '        return new String[] {"SDL2", "main"};\n'
        '    }\n}\n' % PACKAGE)
    classes = os.path.join(OUT, 'classes')
    shutil.rmtree(classes, ignore_errors=True)
    os.makedirs(classes)
    files = sorted(glob.glob(os.path.join(src, '**', '*.java'), recursive=True))
    # (Java 8's classes for the language, lambdas' LambdaMetafactory among them, which d8 makes
    # into Android's; android.jar for Android's)
    run(['javac', '-nowarn', '-Xlint:-options', '--release', '8', '-classpath', ANDROID_JAR, '-d', classes] + files)
    dex = os.path.join(OUT, 'dex')
    shutil.rmtree(dex, ignore_errors=True)
    os.makedirs(dex)
    # (the classes as a jar: d8 fails on some inner classes given one by one)
    jar = os.path.join(OUT, 'classes.jar')
    with zipfile.ZipFile(jar, 'w') as z:
        for f in sorted(glob.glob(os.path.join(classes, '**', '*.class'), recursive=True)):
            z.write(f, os.path.relpath(f, classes).replace(os.sep, '/'))
    run([os.path.join(BUILD_TOOLS, 'd8'), '--release', '--lib', ANDROID_JAR, '--min-api', str(API),
         '--output', dex, jar])
    return os.path.join(dex, 'classes.dex')


MANIFEST = '''<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android"
    package="%(package)s" android:installLocation="auto">
    <uses-feature android:glEsVersion="0x00020000" />
    <uses-feature android:name="android.hardware.touchscreen" android:required="false" />
    <uses-feature android:name="android.hardware.type.pc" android:required="false" />
    <uses-permission android:name="android.permission.INTERNET" />
    <application android:label="OpenCiv2" android:icon="@mipmap/ic_launcher"
        android:allowBackup="true" android:extractNativeLibs="true"
        android:theme="@android:style/Theme.NoTitleBar.Fullscreen" android:hardwareAccelerated="true">
        <activity android:name="%(package)s.OpenCiv2Activity" android:label="OpenCiv2"
            android:alwaysRetainTaskState="true" android:launchMode="singleInstance"
            android:screenOrientation="sensorLandscape"
            android:configChanges="layoutDirection|locale|orientation|uiMode|screenLayout|screenSize|smallestScreenSize|keyboard|keyboardHidden|navigation"
            android:preferMinimalPostProcessing="true" android:exported="true">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity>
    </application>
</manifest>
'''


def assets():
    """build/android/assets: data/native as data/, and files.txt listing it
    (its first line the version: android.c copies anew when it changes)."""
    a = os.path.join(OUT, 'assets')
    shutil.rmtree(a, ignore_errors=True)
    native = os.path.join(ROOT, 'data', 'native')
    shutil.copytree(native, os.path.join(a, 'data'))
    lines = []
    for f in sorted(glob.glob(os.path.join(native, '**', '*'), recursive=True)):
        if os.path.isfile(f):
            lines.append('%d %s' % (os.path.getsize(f), os.path.relpath(f, native).replace(os.sep, '/')))
    version = subprocess.run(['git', 'rev-parse', '--short', 'HEAD'], cwd=ROOT, capture_output=True,
                             text=True).stdout.strip()
    open(os.path.join(a, 'files.txt'), 'w').write('OpenCiv2 %s %d files\n' % (version, len(lines)) +
                                                  '\n'.join(lines) + '\n')
    return a


def keystore():
    ks = os.environ.get('KEYSTORE') or os.path.join(OUT, 'debug.keystore')
    alias = os.environ.get('KEY_ALIAS', 'debug')
    pw = os.environ.get('KEY_PASS', 'android')
    if not os.path.exists(ks):
        run(['keytool', '-genkeypair', '-keystore', ks, '-storepass', pw, '-keypass', pw, '-alias', alias,
             '-keyalg', 'RSA', '-keysize', '2048', '-validity', '10000', '-dname', 'CN=OpenCiv2 debug'])
    return ks, alias, pw


def main():
    abis = os.environ.get('ABIS', 'arm64-v8a').split()
    os.makedirs(OUT, exist_ok=True)
    if not glob.glob(os.path.join(build_port.CDIR, 'civ2_wasm*.c')):
        sys.exit('no build/wasm/c: tools/build_port.py module c first')
    libs = {}
    for abi in abis:
        sdl_so, sdl_inc = sdl_lib(abi)
        libs[abi] = (sdl_so, game_lib(abi, sdl_so, sdl_inc))
    dex = java_dex()
    a = assets()
    open(os.path.join(OUT, 'AndroidManifest.xml'), 'w').write(MANIFEST % {'package': PACKAGE})
    res = os.path.join(OUT, 'res.zip')
    run([os.path.join(BUILD_TOOLS, 'aapt2'), 'compile', '--dir',
         os.path.join(SDL, 'android-project', 'app', 'src', 'main', 'res'), '-o', res])
    unsigned = os.path.join(OUT, 'unsigned.apk')
    run([os.path.join(BUILD_TOOLS, 'aapt2'), 'link', '-o', unsigned, '-I', ANDROID_JAR,
         '--manifest', os.path.join(OUT, 'AndroidManifest.xml'), '-A', a, res,
         '--min-sdk-version', str(API), '--target-sdk-version', '34',
         '--version-code', os.environ.get('VERSION_CODE', '1'),
         '--version-name', os.environ.get('VERSION_NAME', '0.1')])
    # the code and the libraries added (aapt2 leaves them out)
    with zipfile.ZipFile(unsigned, 'a', zipfile.ZIP_DEFLATED) as z:
        z.write(dex, 'classes.dex')
        for abi, (sdl_so, game_so) in libs.items():
            z.write(sdl_so, 'lib/%s/libSDL2.so' % abi)
            z.write(game_so, 'lib/%s/libmain.so' % abi)
    aligned = os.path.join(OUT, 'aligned.apk')
    run([os.path.join(BUILD_TOOLS, 'zipalign'), '-f', '-p', '4', unsigned, aligned])
    ks, alias, pw = keystore()
    apk = os.path.join(ROOT, 'build', 'OpenCiv2.apk')
    run([os.path.join(BUILD_TOOLS, 'apksigner'), 'sign', '--ks', ks, '--ks-key-alias', alias,
         '--ks-pass', 'pass:' + pw, '--key-pass', 'pass:' + pw, '--out', apk, aligned])
    print('built %s (%d MB, %s)' % (os.path.relpath(apk, ROOT), os.path.getsize(apk) >> 20, ', '.join(abis)))


if __name__ == '__main__':
    main()
