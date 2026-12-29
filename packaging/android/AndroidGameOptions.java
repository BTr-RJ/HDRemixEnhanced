package org.ssf2t.hdremix.dev;

import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;
import java.util.List;
import java.util.function.UnaryOperator;

final class AndroidGameOptions {
    static final String PRESENTATION = "display_presentation";
    static final String FIGHT_AREA = "fight_area";
    private static final String[] PROFILES = {"Low", "Performance", "Balanced", "Quality", "Custom"};
    private static final int BALANCED = 2;
    private static final int CUSTOM = 4;
    private static final String[] SCALE_LABELS = {"25% (320 × 180)", "50% (640 × 360)",
        "75% (960 × 540)", "100% (1280 × 720)"};
    private static final int[] SCALES = {25, 50, 75, 100};
    private static final String[] FILTER_LABELS = {"Game default", "Off", "2×", "4×"};
    private static final int[] FILTERS = {-1, 0, 2, 3};
    private static final String[] EFFECT_LABELS = {"Off", "FXAA", "FXAA Extreme"};
    private static final String[] EFFECTS = {"none", "fxaa", "fxaa_extreme"};
    private static final String[] PRESENT_LABELS = {"Automatic", "FIFO"};
    private static final String[] TOUCH_LABELS = {"Control size", "Distance from screen edges",
        "Stick height", "Button height", "Control opacity"};
    private static final String[] TOUCH_KEYS = {"touch_size", "touch_inset", "stick_lift",
        "button_lift", "touch_opacity"};
    private static final int[] TOUCH_MIN = {85, 0, 0, 0, 20};
    private static final int[] TOUCH_MAX = {130, 100, 100, 100, 100};
    private static final int[] TOUCH_DEFAULT = {100, 0, 0, 0, 100};

    private final SharedPreferences preferences;

    AndroidGameOptions(Context context) {
        preferences = context.getSharedPreferences("android_game_options", Context.MODE_PRIVATE);
    }

    private int bounded(String key, int fallback, int min, int max) {
        return Math.max(min, Math.min(max, preferences.getInt(key, fallback)));
    }

    private int choice(String key, int fallback, String[] values) {
        return bounded(key, fallback, 0, values.length - 1);
    }

    private int touchValue(int index) {
        return bounded(TOUCH_KEYS[index], TOUCH_DEFAULT[index], TOUCH_MIN[index], TOUCH_MAX[index]);
    }

    boolean hideWithGamepad() {
        return preferences.getBoolean("hide_with_gamepad", true);
    }

    boolean showSettingsIcon() { return preferences.getBoolean("show_settings_icon", true); }
    TouchLayout individualLayout() { return TouchLayout.decode(preferences.getString("touch_layout_v1", null)); }
    void resetTouchDefaults(SharedPreferences.Editor edit) {
        for (int i = 0; i < TOUCH_KEYS.length; ++i) edit.putInt(TOUCH_KEYS[i], TOUCH_DEFAULT[i]);
        edit.putBoolean("left_handed", false);
    }
    private void addLayoutEditor(LinearLayout content, UnaryOperator<String> translate, Runnable saved) {
        android.widget.Button button = new android.widget.Button(content.getContext());
        button.setText(translate.apply("Edit control layout"));
        button.setOnClickListener(view -> TouchLayoutEditor.show(content.getContext(), this, preferences, translate, saved));
        content.addView(button);
    }

    static boolean stretch(SharedPreferences choices) {
        return "stretch".equals(choices.getString(PRESENTATION, "letterbox"));
    }

    String graphicsProfile() {
        return PROFILES[choice("profile", BALANCED, PROFILES)];
    }

    void graphicsPage(LinearLayout content, UnaryOperator<String> translate) {
        Spinner profile = addChoice(content, translate.apply("Graphics profile"), translated(PROFILES, translate),
            choice("profile", BALANCED, PROFILES));
        LinearLayout custom = new LinearLayout(content.getContext());
        custom.setOrientation(LinearLayout.VERTICAL);
        content.addView(custom);
        bindChoice(custom, translate, "Internal resolution", "scale", 1, SCALE_LABELS);
        bindChoice(custom, translate, "Texture filtering", "filter", 1, FILTER_LABELS);
        bindChoice(custom, translate, "Post-processing", "effect", 0, EFFECT_LABELS);
        bindChoice(custom, translate, "Presentation", "present", 0, PRESENT_LABELS);
        custom.setVisibility(profile.getSelectedItemPosition() == CUSTOM ? View.VISIBLE : View.GONE);
        onSelection(profile, position -> {
            preferences.edit().putInt("profile", position).apply();
            custom.setVisibility(position == CUSTOM ? View.VISIBLE : View.GONE);
        });
    }

    void controlsPage(LinearLayout content, UnaryOperator<String> translate) {
        addSwitch(content, translate.apply("Show settings icon during play"), showSettingsIcon())
            .setOnCheckedChangeListener((view, enabled) -> preferences.edit().putBoolean("show_settings_icon", enabled).apply());
        addLayoutEditor(content, translate, () -> {
            content.removeAllViews(); controlsPage(content, translate);
        });
        for (int index = 0; index < TOUCH_KEYS.length; ++index) {
            String key = TOUCH_KEYS[index];
            addSlider(content, translate.apply(TOUCH_LABELS[index]), TOUCH_MIN[index], TOUCH_MAX[index],
                touchValue(index), value -> preferences.edit().putInt(key, value).apply());
        }
        addSwitch(content, translate.apply("Left-handed layout"), preferences.getBoolean("left_handed", false))
            .setOnCheckedChangeListener((view, enabled) -> preferences.edit().putBoolean("left_handed", enabled).apply());
        addSwitch(content, translate.apply("Hide touch controls with a physical controller"), hideWithGamepad())
            .setOnCheckedChangeListener((view, enabled) -> preferences.edit().putBoolean("hide_with_gamepad", enabled).apply());
    }

    private static String[] translated(String[] values, UnaryOperator<String> translate) {
        return java.util.Arrays.stream(values).map(translate).toArray(String[]::new);
    }

    private void bindChoice(LinearLayout rows, UnaryOperator<String> translate, String label, String key,
                            int fallback, String[] values) {
        Spinner selected = addChoice(rows, translate.apply(label), translated(values, translate), choice(key, fallback, values));
        onSelection(selected, position -> preferences.edit().putInt(key, position).apply());
    }

    private static void onSelection(Spinner spinner, java.util.function.IntConsumer changed) {
        spinner.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(android.widget.AdapterView<?> parent, View item, int position, long id) {
                changed.accept(position);
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent) {}
        });
    }

    void applyTouch(TouchPad pad) {
        pad.applyLayout(touchValue(0), touchValue(1), touchValue(2), touchValue(3), touchValue(4),
            preferences.getBoolean("left_handed", false));
        pad.setIndividualLayout(individualLayout());
    }

    void appendGraphicsArguments(List<String> args) {
        int profile = choice("profile", BALANCED, PROFILES);
        // MAILBOX can leave the menu showing stale frames on the Edge 50 Pro
        // while the game continues running. Keep the preset swapchains in FIFO.
        // Custom still lets the player explicitly select Automatic.
        if (profile != CUSTOM || choice("present", 0, PRESENT_LABELS) == 1) {
            args.add("--vulkan_allow_present_mode_immediate=false");
            args.add("--vulkan_allow_present_mode_mailbox=false");
            args.add("--vulkan_allow_present_mode_fifo_relaxed=false");
        }
        // Preserve the player's existing TOML values in the default profile.
        if (profile == BALANCED) return;
        int scale = profile == 0 ? 0 : profile == 1 ? 1 : profile == 3 ? 3 :
            choice("scale", 1, SCALE_LABELS);
        int filter = profile == CUSTOM ? choice("filter", 1, FILTER_LABELS) : profile == 3 ? 3 : 1;
        int effect = profile == CUSTOM ? choice("effect", 0, EFFECT_LABELS) : 0;
        args.add("--ssf2t_internal_render_scale=" + SCALES[scale]);
        args.add("--anisotropic_override=" + FILTERS[filter]);
        args.add("--swap_post_effect=" + EFFECTS[effect]);
    }

    void show(Context context, Runnable updated) {
        LinearLayout content = new LinearLayout(context);
        content.setOrientation(LinearLayout.VERTICAL);
        int padding = Math.round(context.getResources().getDisplayMetrics().density * 20);
        content.setPadding(padding, padding / 2, padding, 0);
        ScrollView scroll = new ScrollView(context);
        scroll.addView(content);

        Spinner profile = addChoice(content, "Graphics profile", PROFILES,
            choice("profile", BALANCED, PROFILES));
        TextView profileNote = new TextView(context);
        profileNote.setText("Balanced keeps the current game settings. Graphics changes apply on the next launch.");
        content.addView(profileNote);
        LinearLayout custom = new LinearLayout(context);
        custom.setOrientation(LinearLayout.VERTICAL);
        content.addView(custom);
        Spinner scale = addChoice(custom, "Internal resolution", SCALE_LABELS,
            choice("scale", 1, SCALE_LABELS));
        Spinner filtering = addChoice(custom, "Texture filtering", FILTER_LABELS,
            choice("filter", 1, FILTER_LABELS));
        Spinner effect = addChoice(custom, "Post-processing", EFFECT_LABELS,
            choice("effect", 0, EFFECT_LABELS));
        Spinner present = addChoice(custom, "Presentation", PRESENT_LABELS,
            choice("present", 0, PRESENT_LABELS));
        profile.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(android.widget.AdapterView<?> parent, View item, int position, long id) {
                custom.setVisibility(position == CUSTOM ? View.VISIBLE : View.GONE);
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent) {}
        });
        custom.setVisibility(profile.getSelectedItemPosition() == CUSTOM ? View.VISIBLE : View.GONE);

        SeekBar[] sliders = new SeekBar[TOUCH_KEYS.length];
        for (int index = 0; index < sliders.length; ++index) {
            sliders[index] = addSlider(content, TOUCH_LABELS[index], TOUCH_MIN[index], TOUCH_MAX[index],
                touchValue(index));
        }
        Switch leftHanded = addSwitch(content, "Left-handed layout", preferences.getBoolean("left_handed", false));
        Switch autoHide = addSwitch(content, "Hide touch controls with a physical controller", hideWithGamepad());
        Switch settingsIcon = addSwitch(content, AndroidLauncherFiles.translate("Show settings icon during play"), showSettingsIcon());
        addLayoutEditor(content, AndroidLauncherFiles::translate, () -> {
            for (int i = 0; i < sliders.length; ++i) sliders[i].setProgress(touchValue(i));
            leftHanded.setChecked(preferences.getBoolean("left_handed", false));
            updated.run();
        });
        new AlertDialog.Builder(context)
            .setTitle("Android settings")
            .setView(scroll)
            .setNeutralButton(AndroidLauncherFiles.translate("Save States"), (dialog, button) -> MainActivity.openSaveStates())
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Save", (dialog, button) -> {
                SharedPreferences.Editor edit = preferences.edit()
                    .putInt("profile", profile.getSelectedItemPosition())
                    .putInt("scale", scale.getSelectedItemPosition())
                    .putInt("filter", filtering.getSelectedItemPosition())
                    .putInt("effect", effect.getSelectedItemPosition())
                    .putInt("present", present.getSelectedItemPosition())
                    .putBoolean("left_handed", leftHanded.isChecked())
                    .putBoolean("hide_with_gamepad", autoHide.isChecked())
                    .putBoolean("show_settings_icon", settingsIcon.isChecked());
                for (int index = 0; index < sliders.length; ++index) {
                    edit.putInt(TOUCH_KEYS[index], sliders[index].getProgress());
                }
                if (edit.commit()) {
                    updated.run();
                } else {
                    Toast.makeText(context, "Settings could not be saved.", Toast.LENGTH_SHORT).show();
                }
            })
            .show();
    }

    private static Spinner addChoice(LinearLayout rows, String label, String[] values, int selected) {
        Context context = rows.getContext();
        TextView title = new TextView(context);
        title.setText(label);
        rows.addView(title);
        Spinner spinner = new Spinner(context);
        spinner.setId(View.generateViewId());
        title.setLabelFor(spinner.getId());
        ArrayAdapter<String> adapter = new ArrayAdapter<>(context, android.R.layout.simple_spinner_item, values);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinner.setAdapter(adapter);
        spinner.setMinimumHeight(Math.round(context.getResources().getDisplayMetrics().density * 48));
        rows.addView(spinner, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        spinner.setSelection(selected);
        return spinner;
    }

    private static SeekBar addSlider(LinearLayout rows, String label, int min, int max, int current) {
        return addSlider(rows, label, min, max, current, value -> {});
    }

    private static SeekBar addSlider(LinearLayout rows, String label, int min, int max, int current,
                                     java.util.function.IntConsumer changed) {
        TextView title = new TextView(rows.getContext());
        SeekBar bar = new SeekBar(rows.getContext());
        bar.setId(View.generateViewId());
        title.setLabelFor(bar.getId());
        title.setText(label + " · " + current + "%");
        rows.addView(title);
        rows.addView(bar, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        bar.setMax(max);
        bar.setMin(min);
        bar.setProgress(current);
        bar.setMinimumHeight(Math.round(rows.getResources().getDisplayMetrics().density * 48));
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar seekBar, int value, boolean fromUser) {
                title.setText(label + " · " + value + "%");
                if (fromUser) changed.accept(value);
            }
            @Override public void onStartTrackingTouch(SeekBar seekBar) {}
            @Override public void onStopTrackingTouch(SeekBar seekBar) {}
        });
        return bar;
    }

    private static Switch addSwitch(LinearLayout rows, String label, boolean enabled) {
        Switch control = new Switch(rows.getContext());
        control.setText(label);
        control.setChecked(enabled);
        control.setMinHeight(Math.round(rows.getResources().getDisplayMetrics().density * 48));
        rows.addView(control, ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        return control;
    }
}
