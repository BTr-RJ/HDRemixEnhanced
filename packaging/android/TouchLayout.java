package org.ssf2t.hdremix.dev;

/** Persistent, density-independent placement. No native addresses or input state. */
final class TouchLayout {
    static final int COUNT = 9, STICK = 8;
    final boolean[] custom = new boolean[COUNT];
    final float[] x = new float[COUNT], y = new float[COUNT], scale = new float[COUNT];

    TouchLayout() { reset(); }

    void reset() {
        java.util.Arrays.fill(custom, false);
        java.util.Arrays.fill(x, .5f);
        java.util.Arrays.fill(y, .5f);
        java.util.Arrays.fill(scale, 1f);
    }

    String encode() {
        StringBuilder text = new StringBuilder("1");
        for (int i = 0; i < COUNT; ++i) {
            text.append(';').append(custom[i] ? 1 : 0).append(',')
                .append(x[i]).append(',').append(y[i]).append(',').append(scale[i]);
        }
        return text.toString();
    }

    static TouchLayout decode(String text) {
        TouchLayout result = new TouchLayout();
        if (text == null || text.length() > 2048) return result;
        try {
            String[] entries = text.split(";", -1);
            if (entries.length != COUNT + 1 || !entries[0].equals("1")) return result;
            for (int i = 0; i < COUNT; ++i) {
                String[] v = entries[i + 1].split(",", -1);
                if (v.length != 4 || !(v[0].equals("0") || v[0].equals("1")))
                    return new TouchLayout();
                float x = Float.parseFloat(v[1]), y = Float.parseFloat(v[2]);
                float scale = Float.parseFloat(v[3]);
                if (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(scale)
                        || x < 0 || x > 1 || y < 0 || y > 1 || scale < .6f || scale > 1.6f)
                    return new TouchLayout();
                result.custom[i] = v[0].equals("1");
                result.x[i] = x; result.y[i] = y; result.scale[i] = scale;
            }
            return result;
        } catch (RuntimeException invalid) { return new TouchLayout(); }
    }
}
