package org.ssf2t.hdremix.dev;

import android.app.Dialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;
import java.util.function.UnaryOperator;

/** Edits a private draft. Preview never sends game input or calls JNI. */
final class TouchLayoutEditor {
    static void show(Context context, AndroidGameOptions options, SharedPreferences preferences,
                     UnaryOperator<String> translate, Runnable saved) {
        Dialog dialog = new Dialog(context);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        LinearLayout root = new LinearLayout(context);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(Color.rgb(14, 20, 30));
        TextView help = new TextView(context);
        help.setText(translate.apply("Drag each control. Select a control to resize it."));
        help.setTextColor(Color.WHITE);
        root.addView(help);
        LinearLayout toolbar = new LinearLayout(context);
        root.addView(toolbar, new LinearLayout.LayoutParams(-1, -2));
        TextView selected = new TextView(context);
        selected.setTextColor(Color.WHITE);
        selected.setText(translate.apply("Select a control"));
        toolbar.addView(selected, new LinearLayout.LayoutParams(0, -2, 1));
        SeekBar size = new SeekBar(context);
        size.setMin(60); size.setMax(160); size.setProgress(100); size.setEnabled(false);
        size.setContentDescription(translate.apply("Selected control size"));
        toolbar.addView(size, new LinearLayout.LayoutParams(0, -2, 2));
        TouchPad preview = new TouchPad(context, true);
        TouchLayout draft = options.individualLayout();
        options.applyTouch(preview);
        preview.setIndividualLayout(draft);
        root.addView(preview, new LinearLayout.LayoutParams(-1, 0, 1));
        boolean[] reset = {false};
        preview.setSelectionListener(index -> {
            size.setEnabled(index >= 0);
            size.setProgress(preview.selectedSize());
            selected.setText(translate.apply(preview.selectedLabel()) + (index < 0 ? "" : " · " + preview.selectedSize() + "%"));
        });
        size.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar bar, int value, boolean fromUser) {
                if (!fromUser) return;
                preview.resizeSelected(value);
                selected.setText(translate.apply(preview.selectedLabel()) + " · " + value + "%");
            }
            @Override public void onStartTrackingTouch(SeekBar bar) {}
            @Override public void onStopTrackingTouch(SeekBar bar) {}
        });
        Button defaults = button(context, toolbar, translate.apply("Restore default layout"));
        defaults.setOnClickListener(view -> {
            draft.reset(); reset[0] = true;
            preview.applyLayout(100, 0, 0, 0, 100, false);
            size.setProgress(100);
            selected.setText(translate.apply(preview.selectedLabel()));
        });
        Button cancel = button(context, toolbar, translate.apply("Cancel"));
        cancel.setOnClickListener(view -> dialog.dismiss());
        Button save = button(context, toolbar, translate.apply("Save"));
        save.setOnClickListener(view -> {
            SharedPreferences.Editor edit = preferences.edit().putString("touch_layout_v1", draft.encode());
            if (reset[0]) options.resetTouchDefaults(edit);
            if (edit.commit()) { saved.run(); dialog.dismiss(); }
            else Toast.makeText(context, translate.apply("Settings could not be saved."), Toast.LENGTH_SHORT).show();
        });
        dialog.setContentView(root);
        dialog.show();
        Window window = dialog.getWindow();
        if (window != null) {
            window.setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT);
            window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            window.getInsetsController().hide(android.view.WindowInsets.Type.systemBars());
            window.getInsetsController().setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        }
    }

    private static Button button(Context context, LinearLayout row, String label) {
        Button button = new Button(context);
        button.setText(label);
        row.addView(button);
        return button;
    }
}
