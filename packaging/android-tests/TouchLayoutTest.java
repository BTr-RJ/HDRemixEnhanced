package org.ssf2t.hdremix.dev;

public final class TouchLayoutTest {
    private static void check(boolean ok) { if (!ok) throw new AssertionError(); }
    public static void main(String[] args) {
        TouchLayout layout = new TouchLayout();
        for (int i = 0; i < TouchLayout.COUNT; ++i) {
            check(!layout.custom[i] && layout.scale[i] == 1);
            layout.custom[i] = true; layout.x[i] = i / 8f; layout.y[i] = 1 - i / 8f;
            layout.scale[i] = i % 2 == 0 ? .6f : 1.6f;
        }
        String saved = layout.encode();
        TouchLayout restored = TouchLayout.decode(saved);
        check(restored.encode().equals(saved));
        // Invalid input must reject the entire draft, including earlier valid entries.
        for (String invalid : new String[]{null, "", "2" + saved.substring(1), saved + ";",
                saved.substring(0, saved.length()-1), saved.replace("1.6", "NaN"),
                saved.replace("1.6", "Infinity"), saved.replace("1.6", "99"),
                saved.replace("0.6", "0.59"), saved.replace("0.875", "-1")}) {
            TouchLayout rejected = TouchLayout.decode(invalid);
            check(rejected.encode().equals(new TouchLayout().encode()));
        }
        restored.x[0] = .7f;
        check(layout.x[0] == 0); // A cancelled draft cannot alter the saved model.
        restored.reset();
        check(restored.encode().equals(new TouchLayout().encode()));
        System.out.println("touch layout persistence: pass (9 controls, boundaries, malformed data, independent draft, reset)");
    }
}
