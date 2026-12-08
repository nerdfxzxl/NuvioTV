package com.nuvio.tv.nativeui;

import java.util.Arrays;

// Same JNI class and signatures as the Kotlin contract; exercises the real
// C functions using the host JVM, without starting SDL or touching account data.
public final class LegacyNativeBridge {
    static native boolean nativeRendererLinked();
    static native float[] nativeViewport(int width, int height, boolean mobile);
    static native int[] nativeMoveFocus(int[] counts, int[] remembered, int row, int col, int dx, int dy);
    static void require(boolean value, String message) {
        if (!value) throw new AssertionError(message);
    }
    public static void main(String[] args) {
        System.load(args[0]);
        require(!nativeRendererLinked(), "Host probe must not claim GPU renderer linkage");
        require(Arrays.equals(nativeViewport(1920,1080,false),new float[]{1920,1080}), "TV canvas");
        require(Arrays.equals(nativeViewport(2400,1080,true),new float[]{2400,1080}), "wide phone canvas");
        require(Arrays.equals(nativeViewport(1080,2400,true),new float[]{1080,2400}), "portrait canvas");
        int[] counts={6,0,3};
        int[] down=nativeMoveFocus(counts,new int[]{0,0,1},0,4,0,1);
        require(Arrays.equals(down,new int[]{2,1,4,0,1}),"skip empty row and retain column");
        int[] up=nativeMoveFocus(counts,Arrays.copyOfRange(down,2,5),2,1,0,-1);
        require(up[0]==0 && up[1]==4,"remember previous row");
        require(nativeMoveFocus(counts,new int[]{0,0,0},0,5,1,0)[1]==5,"right boundary");
        try {nativeViewport(0,1080,true);throw new AssertionError("bad dimensions accepted");}
        catch(IllegalArgumentException expected){}
        try {nativeMoveFocus(counts,new int[]{0,0,0},1,0,0,1);throw new AssertionError("empty row accepted");}
        catch(IllegalArgumentException expected){}
        System.out.println("Native JNI viewport/focus checks passed");
    }
}
