"""Verify every packaged native Home ABI and pinned font asset."""
import pathlib, zipfile, struct, hashlib, os, subprocess, tempfile
expected={"armeabi-v7a":(1,40),"arm64-v8a":(2,183),"x86":(1,3),"x86_64":(2,62)}
nm=next(pathlib.Path(os.environ["ANDROID_HOME"]).glob("ndk/29.0.14206865/toolchains/llvm/prebuilt/*/bin/llvm-nm"))
seen=set()
for apk in pathlib.Path("app/build/outputs/apk/full/release").glob("*.apk"):
    with zipfile.ZipFile(apk) as z:
        abis={n.split("/")[1] for n in z.namelist() if n.startswith("lib/") and n.endswith(".so")}
        for abi in abis:
            b=z.read(f"lib/{abi}/libreborn_home.so")
            assert b[:4]==b"\x7fELF" and b[4]==expected[abi][0] and struct.unpack_from("<H",b,18)[0]==expected[abi][1],abi
            with tempfile.NamedTemporaryFile(suffix=".so") as f:
                f.write(b);f.flush()
                symbols=subprocess.check_output([str(nm),"-D",f.name],text=True)
                for s in ("nativeCreate","nativeFrame","nativeVideoFrame","nativeMenuMask"):
                    assert "Java_com_nuvio_tv_nativeui_NativeHomeEngine_"+s in symbols,s
            seen.add(abi);print(apk.name,abi,hashlib.sha256(b).hexdigest())
        for f in ("InterDisplay-Regular.ttf","InterDisplay-Medium.ttf","InterDisplay-Bold.ttf","JetBrainsMonoNL-Regular.ttf","JetBrainsMonoNL-SemiBold.ttf","Montserrat-ExtraLight-Relogio.ttf"):
            assert z.getinfo("assets/reborn-home/fonts/"+f).file_size>0,f
assert seen==set(expected),seen
print("3B native Home packaging verified")
