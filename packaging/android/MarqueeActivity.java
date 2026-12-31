package org.ssf2t.hdremix.dev;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.Typeface;
import android.graphics.BitmapFactory;
import android.graphics.Bitmap;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

public final class MarqueeActivity extends Activity {
    private enum Page {
        PLAY("Play"), ONLINE("Online"), GRAPHICS("Graphics"), CONTROLS("Controls"),
        AUDIO("Audio & Voice"), ENHANCED("Enhanced"), INSTALLATION("Installation"),
        UPDATES("Updates"), ABOUT("About"), LANGUAGE("Language");

        final String label;
        Page(String label) { this.label = label; }
    }

    static final String GAME_LANGUAGE = "game_language";
    static final String OPEN_SOCIAL = "open_social";
    private static final int PICK_GAME = 101, PICK_UPDATE = 102, PICK_EOS = 103, PICK_MUSIC = MarqueeUpdates.SOURCES_REQUEST + 1;
    private static final int BACKGROUND = 0xff101019, PANEL = 0xff201b28, TEXT = 0xfff8eade;
    private static final int MUTED = 0xffc9bdcf, GOLD = 0xffffb768, BORDER = 0xff544257;
    private static final String[] LANGUAGE_KEYS = {"en-US", "fr-FR", "de-DE", "it-IT", "es-ES", "pt-BR"};
    private static final String[] LANGUAGE_LABELS = {"English", "Français", "Deutsch", "Italiano", "Español", "Português Brasil"};
    private static final String GAME_URI = "xbla_uri", UPDATE_URI = "tu023_uri";

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService io = Executors.newSingleThreadExecutor();
    private SharedPreferences preferences;
    private AndroidGameOptions gameOptions;
    private MarqueeUpdates updates;
    private Page page = Page.PLAY;
    private int gameState = -1;
    private boolean busy;
    private boolean openingGame;
    private boolean watchingAccount;
    private String task = "";
    private String updateStatus = "";
    private TextView taskView;
    private TextView accountView;
    private ProgressBar installProgress;
    private Button playButton;
    private LinearLayout root, tabs, content;
    private HorizontalScrollView tabScroll;
    private ScrollView pages;
    private ImageView headerArt;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        preferences = AndroidOnline.choices(this);
        if (preferences.contains("ultra")) {
            boolean both = preferences.getBoolean("ultra", false);
            preferences.edit().putBoolean("evil_ryu", preferences.getBoolean("evil_ryu", both))
                .putBoolean("violent_ken", preferences.getBoolean("violent_ken", both))
                .remove("ultra").apply();
        }
        gameOptions = new AndroidGameOptions(this);
        updates = new MarqueeUpdates(this, text -> {
            updateStatus = text;
            if (page == Page.UPDATES) drawPage(false);
            if (page == Page.PLAY && playButton != null) {
                playButton.setEnabled(gameState == AndroidLauncherFiles.READY && !busy && !updates.blocksPlay());
            }
        });
        if (state != null) page = Page.values()[state.getInt("page", 0)];
        AndroidLauncherFiles.setLanguage(preferences.getString("launcher_language", "en-US"));
        buildShell();
        checkGame();
        drawPage(false);
        loadHeaderArt();
        if (preferences.getBoolean("automatic_updates", true) && updates.configured()) updates.check();
    }

    @Override protected void onResume() {
        super.onResume();
        openingGame = false;
        EosBridgeHost.setForeground(true);
        configureBars();
        if (page == Page.ONLINE) updateAccount();
        if (page == Page.PLAY && playButton != null) {
            playButton.setEnabled(gameState == AndroidLauncherFiles.READY && !busy && !updates.blocksPlay());
        }
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        state.putInt("page", page.ordinal());
        super.onSaveInstanceState(state);
    }

    @Override protected void onDestroy() {
        stopPreview();
        handler.removeCallbacksAndMessages(null);
        io.shutdownNow();
        updates.close();
        super.onDestroy();
    }

    private void configureBars() {
        WindowInsetsController controller = getWindow().getInsetsController();
        if (controller == null) return;
        controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        controller.hide(WindowInsets.Type.systemBars());
    }

    private void buildShell() {
        getWindow().setDecorFitsSystemWindows(false);
        root = column();
        root.setBackgroundColor(BACKGROUND);
        root.setOnApplyWindowInsetsListener((view, insets) -> {
            Insets safe = insets.getInsets(WindowInsets.Type.displayCutout() | WindowInsets.Type.systemBars());
            view.setPadding(safe.left, safe.top, safe.right, safe.bottom);
            return insets;
        });
        FrameLayout header = new FrameLayout(this);
        header.setBackground(new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
            new int[]{0xff200d15, 0xff3c151b, 0xff78321e}));
        root.addView(header, rowParams(-1, dp(88)));
        headerArt = new ImageView(this);
        headerArt.setScaleType(ImageView.ScaleType.FIT_END);
        header.addView(headerArt, new FrameLayout.LayoutParams(-1, -1, Gravity.END));
        LinearLayout wordmark = column();
        wordmark.setGravity(Gravity.CENTER_VERTICAL);
        wordmark.setPadding(dp(22), 0, dp(16), 0);
        header.addView(wordmark, new FrameLayout.LayoutParams(-1, -1));
        TextView title = label("HD REMIX ENHANCED", 29, Color.WHITE);
        title.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD_ITALIC));
        title.setShadowLayer(dp(3), dp(1), dp(2), 0xff220711);
        wordmark.addView(title);
        TextView edition = label("BTr-RJ", 13, GOLD);
        edition.setTypeface(Typeface.DEFAULT_BOLD);
        wordmark.addView(edition);

        tabScroll = new HorizontalScrollView(this);
        tabScroll.setFillViewport(true);
        tabScroll.setHorizontalScrollBarEnabled(false);
        tabScroll.setBackgroundColor(0xff191623);
        tabs = new LinearLayout(this);
        tabs.setPadding(dp(12), dp(4), dp(12), dp(4));
        tabScroll.addView(tabs);
        root.addView(tabScroll, rowParams(-1, -2));
        View divider = new View(this);
        divider.setBackgroundColor(GOLD);
        root.addView(divider, rowParams(-1, dp(1)));
        pages = new ScrollView(this);
        pages.setFillViewport(true);
        pages.setClipToPadding(false);
        root.addView(pages, new LinearLayout.LayoutParams(-1, 0, 1));
        setContentView(root);
        configureBars();
    }

    private void loadHeaderArt() {
        io.execute(() -> {
            final Bitmap image;
            try (InputStream input = getAssets().open("marquee-header.png")) {
                BitmapFactory.Options options = new BitmapFactory.Options();
                options.inSampleSize = 2;
                image = BitmapFactory.decodeStream(input, null, options);
            } catch (IOException ignored) {
                return;
            }
            if (image == null) return;
            runOnUiThread(() -> {
                if (!isDestroyed()) headerArt.setImageBitmap(image);
            });
        });
    }

    private void drawPage(boolean focus) {
        stopPreview();
        tabs.removeAllViews();
        for (Page item : Page.values()) {
            Button tab = new Button(this);
            tab.setAllCaps(false);
            tab.setText(tr(item.label).toUpperCase(Locale.ROOT));
            tab.setTextColor(item == page ? GOLD : TEXT);
            tab.setTextSize(13);
            tab.setMinHeight(dp(48));
            tab.setMinWidth(dp(74));
            tab.setPadding(dp(12), dp(5), dp(12), dp(5));
            tab.setBackground(buttonBackground(item == page ? 0xff3b2531 : 0xff211b2a, item == page ? GOLD : 0xff302636));
            tab.setOnClickListener(view -> open(item, false));
            LinearLayout.LayoutParams layout = rowParams(-2, -2);
            layout.setMargins(dp(2), 0, dp(2), 0);
            tabs.addView(tab, layout);
            if (item == page) {
                tab.setSelected(true);
                if (focus) tab.requestFocus();
                tabScroll.post(() -> tabScroll.smoothScrollTo(Math.max(0, tab.getLeft() - dp(16)), 0));
            }
        }
        pages.removeAllViews();
        content = column();
        content.setPadding(dp(18), dp(12), dp(18), dp(18));
        pages.addView(content, new ScrollView.LayoutParams(-1, -2));
        pages.scrollTo(0, 0);
        taskView = null;
        installProgress = null;
        accountView = null;
        playButton = null;
        withHeading(content, tr(page.label));
        switch (page) {
            case PLAY: showPlay(); break;
            case ONLINE: showOnline(); break;
            case GRAPHICS:
                gameOptions.graphicsPage(card(content, "Graphics profile"), this::tr);
                LinearLayout display = card(content, "Display");
                choose(display, "Presentation", new String[]{"Letterbox", "Stretch"},
                    new String[]{"letterbox", "stretch"}, AndroidGameOptions.PRESENTATION, "letterbox", false);
                choose(display, "Fight Area", new String[]{"Original", "Fill 16:9"},
                    new String[]{"original", "fill_16_9"}, AndroidGameOptions.FIGHT_AREA, "original", false);
                break;
            case CONTROLS:
                gameOptions.controlsPage(card(content, "Virtual controls"), this::tr);
                break;
            case AUDIO: showAudio(); break;
            case ENHANCED:
                LinearLayout gameplay = card(content, "Gameplay");
                toggle(gameplay, "Skip intro", "skip_intro", false);
                toggle(gameplay, "Frame counter", "frame_counter", false);
                toggle(gameplay, "Infinite Time", "infinite_time", false);
                toggle(gameplay, "Classic Arcade player color", "classic_arcade_colour", false);
                choose(gameplay, "CPU opponent colors",
                    new String[]{"HD Remix Default", "Classic SFII Colors", "Random Colors"},
                    new String[]{"remix", "classic", "random"}, "cpu_palette", "remix", false);
                LinearLayout characters = card(content, "Characters");
                toggle(characters, "Enable Akuma", "enable_akuma", false);
                Switch evil = toggle(characters, "Enable Evil Ryu", "evil_ryu", false);
                Switch violent = toggle(characters, "Enable Violent Ken", "violent_ken", false);
                fighterFiles(characters, false, evil, violent);
                break;
            case INSTALLATION: showInstallation(); break;
            case UPDATES: showUpdates(); break;
            case ABOUT: showAbout(); break;
            case LANGUAGE: showLanguage(); break;
        }
    }

    private void open(Page next, boolean focus) {
        page = next;
        drawPage(focus);
    }

    private void showPlay() {
        LinearLayout columns = new LinearLayout(this);
        columns.setOrientation(getResources().getConfiguration().screenWidthDp >= 715 ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        content.addView(columns, rowParams(-1, -2));
        LinearLayout primary = column(), secondary = column();
        if (columns.getOrientation() == LinearLayout.HORIZONTAL) {
            LinearLayout.LayoutParams left = new LinearLayout.LayoutParams(0, -2, 1);
            left.setMarginEnd(dp(12));
            columns.addView(primary, left);
            columns.addView(secondary, new LinearLayout.LayoutParams(0, -2, 1));
        } else {
            columns.addView(primary, rowParams(-1, -2));
            columns.addView(secondary, rowParams(-1, -2));
        }
        LinearLayout game = card(primary, "Installation");
        body(game, status());
        playButton = action(game, "Play", () -> play(false));
        playButton.setEnabled(gameState == AndroidLauncherFiles.READY && !busy && !updates.blocksPlay());
        if (gameState != AndroidLauncherFiles.READY) action(game, "Set up game", () -> open(Page.INSTALLATION, false));
        LinearLayout settings = card(secondary, "Graphics");
        body(settings, tr(gameOptions.graphicsProfile()));
        action(settings, "Graphics", () -> open(Page.GRAPHICS, false));
        LinearLayout online = card(secondary, "Online");
        body(online, accountStatus());
        action(online, "Online", () -> open(Page.ONLINE, false));
    }

    private void showOnline() {
        LinearLayout identity = card(content, "Epic Account");
        accountView = body(identity, accountStatus());
        if (!AndroidOnline.configured(this)) {
            action(identity, "Select EOS configuration", () -> pick(PICK_EOS));
        } else {
            action(identity, "Sign in with Epic", () -> {
                if (AndroidOnline.connect(this)) {
                    watchAccount();
                    updateAccount();
                } else {
                    accountView.setText(tr("Could not start Epic sign-in."));
                }
            });
        }
        toggle(identity, "Online play", "online", true);
        boolean connected = AndroidOnline.connected();
        Button social = action(identity, "Friends and invites", () -> play(true));
        social.setEnabled(gameState == AndroidLauncherFiles.READY && !busy && connected);
        action(identity, "Ranked, leaderboards and Tournament", () -> play(false))
            .setEnabled(gameState == AndroidLauncherFiles.READY && !busy && connected);
        LinearLayout connection = card(content, "Connection profile");
        choose(connection, "Connection profile", new String[]{"Competitive", "Balanced", "High Latency"},
            new String[]{"competitive", "balanced", "high-latency"}, "profile_online", "competitive", false);
        toggle(connection, "Competitive: zero input delay", "zero_delay", false);
        choose(connection, "Preferred route", new String[]{"Automatic", "Direct", "Relay"},
            new String[]{"auto", "direct", "relay"}, "route", "auto", false);
        toggle(connection, "Ping display", "show_ping", true);
        if (EosBridgeHost.isRunning()) watchAccount();
    }

    private static final int PICK_FIGHTERS = PICK_MUSIC + 1;
    private String fighterRoot() { return new File(getFilesDir(),"assets/characters").getAbsolutePath(); }
    private void fighterFiles(LinearLayout parent, boolean diagnostics, Switch evil, Switch violent) {
        TextView status=body(parent,tr("Working..."));
        io.execute(() -> {
            AndroidLauncherFiles.check(new File(getFilesDir(), "game").getAbsolutePath(), getAssets());
            boolean[] ready = new boolean[2];
            String files = AndroidLauncherFiles.fighterStatus(fighterRoot(), ready, diagnostics);
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                if (!diagnostics && (!ready[0] || !ready[1])) {
                    if (!ready[0]) evil.setText(tr("Enable Evil Ryu")+" · "+tr("When available"));
                    if (!ready[1]) violent.setText(tr("Enable Violent Ken")+" · "+tr("When available"));
                    status.setText(files+"\n"+tr("Character repair failed. Reinstall the official package. See About > Diagnostics."));
                } else status.setText(files);
            });
        });
        if (!diagnostics) return;
        body(parent,fighterRoot());
        action(parent,"Use a local v0.4.0 ZIP",()->pick(PICK_FIGHTERS));
        action(parent,"Import character files",()->pick(PICK_FIGHTERS));
        body(parent,tr("Online play requires compatible files on both sides."));
    }
    private void importFighters(Intent data) {
        java.util.List<Uri> picks=new java.util.ArrayList<>();
        if(data.getClipData()!=null) {
            android.content.ClipData clip=data.getClipData();
            for(int i=0;i<Math.min(16,clip.getItemCount());i++) picks.add(clip.getItemAt(i).getUri());
        } else if(data.getData()!=null) picks.add(data.getData());
        io.execute(()->{
            boolean success=!picks.isEmpty();
            for(Uri uri:picks) {
                File file=null;
                try {
                    file=AndroidLauncherFiles.stage(getContentResolver(),uri,getCacheDir(),picks.size()==1 ? 35740362 : 4*1024*1024);
                    if(file==null || !AndroidLauncherFiles.importFighter(fighterRoot(),file.getPath())) success=false;
                } catch(Exception ignored) { success=false; }
                finally { if(file!=null) file.delete(); }
            }
            boolean done=success;
            runOnUiThread(()->{
                if(isDestroyed()) return;
                if(!done) android.widget.Toast.makeText(this,tr("Invalid file"),1).show();
                drawPage(false);
            });
        });
    }
    private String musicRoot() { return new File(getFilesDir(), "custom_music").getAbsolutePath(); }

    private void importMusic(Uri uri, String replace, boolean persistable) {
        io.execute(() -> {
            String status = "!";
            File zip = null;
            try {
                zip = AndroidLauncherFiles.stage(getContentResolver(), uri, getCacheDir(), 512L*1024*1024);
                status = AndroidLauncherFiles.importPack(musicRoot(), zip.getPath(), replace);
                if (status.isEmpty() && persistable) {
                    try {
                        getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    } catch (SecurityException | UnsupportedOperationException ignored) {
                        // The completed import is independent of its source provider.
                    }
                }
            } catch (Exception ignored) {
            } finally { if (zip != null) zip.delete(); }
            String result = status;
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                if (result.equals("!")) android.widget.Toast.makeText(this,tr("Invalid soundtrack pack"),1).show();
                else if (!result.isEmpty()) new android.app.AlertDialog.Builder(this)
                    .setMessage(tr("Replace soundtrack pack?")+" "+result)
                    .setPositiveButton(android.R.string.ok,(dlg,which)->importMusic(uri,result,persistable))
                    .setNegativeButton(android.R.string.cancel,null).show();
                else drawPage(false);
            });
        });
    }

    private static final int PICK_TRACK=PICK_FIGHTERS+1, SAVE_ZIP=PICK_TRACK+1;
    private int musicSlot=67;
    private String pickedPack="";
    private int pickedSlot;
    private boolean editingMusic;
    private android.media.MediaPlayer player;
    private void stopPreview() {
        if(player!=null) {player.release();player=null;}
    }
    @Override protected void onPause() {stopPreview();super.onPause();}
    private void preview(String file,android.widget.SeekBar volume,int begin,int end) {
        stopPreview();
        try {
            if(begin<0 || (begin!=0 || end!=0) && (end<=begin || end>3600000)) throw new IOException();
            android.media.MediaPlayer next=new android.media.MediaPlayer();
            player=next;
            next.setOnErrorListener((p,w,x)->{ if(player==p) stopPreview(); notifyMusic(false); return true; });
            next.setDataSource(file);
            next.setOnPreparedListener(p->{
                if(player!=p) return;
                if(end>p.getDuration()) {stopPreview();notifyMusic(false);return;}
                float v=volume.getProgress()/100f;
                p.setVolume(v,v);
                p.setLooping(true);
                p.start();
                if(end>0) handler.postDelayed(new Runnable(){
                    @Override public void run() {
                        if(player!=p) return;
                        if(p.getCurrentPosition()>=end-15) p.seekTo(begin,android.media.MediaPlayer.SEEK_CLOSEST);
                        handler.postDelayed(this,20);
                    }
                },20);
                handler.postDelayed(()->{if(player==p) stopPreview();},30000);
            });
            next.prepareAsync();
        } catch (Exception ex) {stopPreview();notifyMusic(false);}
    }
    private void notifyMusic(boolean ok) {
        runOnUiThread(()->{
            if(isDestroyed()) return;
            android.widget.Toast.makeText(this,tr(ok?"Saved":"Invalid soundtrack pack"),0).show();
            if(ok && page==Page.AUDIO) drawPage(false);
        });
    }
    private void applyMusicEdit(String op,String id,String value,float gain,int begin,int end) {
        stopPreview();
        int slot=musicSlot;
        io.execute(()->notifyMusic(AndroidLauncherFiles.edit(musicRoot(),op,id,slot,value,gain,begin,end)));
    }
    private void namePack(String id,String name) {
        android.widget.EditText input=new android.widget.EditText(this);
        input.setSingleLine(); input.setText(name); input.selectAll();
        new android.app.AlertDialog.Builder(this).setTitle(tr("Pack name")).setView(input)
            .setPositiveButton(android.R.string.ok,(d,i)->{
                editingMusic=true;
                applyMusicEdit(id.isEmpty()?"create":"rename",id,input.getText().toString().trim(),1,0,0);
            }).setNegativeButton(android.R.string.cancel,null).show();
    }
    private android.widget.EditText milliseconds(LinearLayout parent,String hint,String value) {
        body(parent,tr(hint));
        android.widget.EditText input=new android.widget.EditText(this);
        input.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
        input.setSingleLine();input.setTextColor(TEXT);input.setText(value);
        parent.addView(input,rowParams(-1,dp(48)));
        return input;
    }
    private void musicEditor(LinearLayout panel,String id,String name) {
        action(panel,"Create pack",()->namePack("",""));
        if(id.isEmpty()) return;
        action(panel,editingMusic?"Close editor":"Edit pack",()->{editingMusic=!editingMusic; drawPage(false);});
        if(!editingMusic) return;
        String[] events=AndroidLauncherFiles.events(musicRoot(),id);
        if(events==null) return;
        String[] labels=new String[events.length/5];
        for(int n=0;n<labels.length;n++) labels[n]=events[n*5];
        Spinner picker=new Spinner(this);
        ArrayAdapter<String> choices=new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,labels);
        choices.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        picker.setAdapter(choices);
        picker.setSelection(musicSlot);
        panel.addView(picker,rowParams(-1,dp(54)));
        LinearLayout controls=new LinearLayout(this);
        controls.setOrientation(LinearLayout.VERTICAL);
        panel.addView(controls,rowParams(-1,-2));
        onSelect(picker,i->{
            stopPreview();musicSlot=i;controls.removeAllViews();
            action(controls,"Replace track",()->{pickedPack=id;pickedSlot=i;pick(PICK_TRACK);});
            body(controls,"OGG Vorbis / MP3 / WAV");
            String file=events[i*5+1];
            if(file.isEmpty()) return;
            body(controls,new File(file).getName());
            body(controls,tr("Track volume"));
            android.widget.SeekBar volume=new android.widget.SeekBar(this);
            volume.setProgress(Math.round(Float.parseFloat(events[i*5+2])*100));
            volume.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener(){
                public void onProgressChanged(android.widget.SeekBar bar,int v,boolean user) {
                    if(player!=null) player.setVolume(v/100f,v/100f);
                }
                public void onStartTrackingTouch(android.widget.SeekBar bar){}
                public void onStopTrackingTouch(android.widget.SeekBar bar){}
            });
            controls.addView(volume,rowParams(-1,dp(48)));
            android.widget.EditText start=milliseconds(controls,"Loop start (ms)",events[i*5+3]);
            android.widget.EditText end=milliseconds(controls,"Loop end (ms)",events[i*5+4]);
            body(controls,tr("Set both to zero to loop the whole file."));
            action(controls,"Preview",()->{
                try {preview(file,volume,Integer.parseInt(start.getText().toString()),Integer.parseInt(end.getText().toString()));}
                catch(NumberFormatException ex){ notifyMusic(false); }
            });
            action(controls,"Stop preview",this::stopPreview);
            action(controls,"Save track",()->{
                try {applyMusicEdit("track",id,file,volume.getProgress()/100f,
                       Integer.parseInt(start.getText().toString()),Integer.parseInt(end.getText().toString()));}
                catch(NumberFormatException ex){ notifyMusic(false); }
            });
            action(controls,"Restore original track",()->applyMusicEdit("restore",id,"",1,0,0));
        });
        action(panel,"Rename pack",()->namePack(id,name));
        action(panel,"Export ZIP",()->{
            pickedPack=id;
            Intent out=new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/zip")
                 .addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_TITLE,id+".zip");
            startActivityForResult(out,SAVE_ZIP);
        });
        action(panel,"Original Soundtrack",()->{
            editingMusic=false;
            AndroidLauncherFiles.selectPack(musicRoot(),"",false,Float.parseFloat(AndroidLauncherFiles.packs(musicRoot())[2]));
            drawPage(false);
        });
        action(panel,"Delete pack",()->new android.app.AlertDialog.Builder(this)
            .setMessage(tr("Delete this pack and its audio?")+" "+name)
            .setPositiveButton(android.R.string.ok,(d,n)->applyMusicEdit("delete",id,"",1,0,0))
            .setNegativeButton(android.R.string.cancel,null).show());
    }
    private void musicDocument(Uri uri,boolean export) {
        String pack=pickedPack;
        int slot=pickedSlot;
        io.execute(()->{
            File tmp=null;
            boolean ok=false;
            try {
                if(export) {
                    tmp=new File(getCacheDir(),java.util.UUID.randomUUID()+".zip");
                    if(!AndroidLauncherFiles.edit(musicRoot(),"export",pack,slot,tmp.getPath(),1,0,0)) throw new IOException();
                    try(InputStream input=new java.io.FileInputStream(tmp);
                        java.io.OutputStream output=getContentResolver().openOutputStream(uri,"wt")) {
                        if(output==null) throw new IOException();
                        byte[] buffer=new byte[65536];
                        for(int n;(n=input.read(buffer))!=-1;) output.write(buffer,0,n);
                    }
                    ok=true;
                } else {
                    String name=AndroidLauncherFiles.name(getContentResolver(),uri).toLowerCase(Locale.ROOT);
                    String ext=name.substring(name.lastIndexOf('.'));
                    if(!ext.equals(".ogg") && !ext.equals(".mp3") && !ext.equals(".wav")) throw new IOException();
                    tmp=AndroidLauncherFiles.stage(getContentResolver(),uri,getFilesDir(),128L*1024*1024);
                    File audio=new File(getFilesDir(),java.util.UUID.randomUUID()+ext);
                    if(tmp==null || !tmp.renameTo(audio)) throw new IOException();
                    tmp=audio;
                    ok=AndroidLauncherFiles.edit(musicRoot(),"track",pack,slot,audio.getPath(),1,0,0);
                }
            } catch(Exception ignored) { }
            finally {if(tmp!=null) tmp.delete();}
            notifyMusic(ok);
        });
    }

    private void showAudio() {
        LinearLayout music = card(content,"Custom Soundtrack");
        body(music,tr("Soundtrack changes apply the next time you start the game."));
        String[] list = AndroidLauncherFiles.packs(musicRoot());
        float gain = Float.parseFloat(list[2]);
        Switch enabled = new Switch(this);
        enabled.setText(tr("Custom Music"));
        enabled.setTextColor(TEXT);
        enabled.setMinHeight(dp(48));
        enabled.setChecked(list[1].equals("1"));
        music.addView(enabled,rowParams(-1,-2));
        body(music,tr("Soundtrack Pack"));
        Spinner selector = new Spinner(this);
        int size = list.length/3;
        String[] names = new String[size];
        names[0] = tr("Original Soundtrack");
        int current = 0;
        for(int i=1;i<size;i++) {
            names[i]=list[i*3+1];
            if(list[0].equals(list[i*3])) current=i;
        }
        ArrayAdapter<String> choices = new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,names);
        choices.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        selector.setAdapter(choices);
        selector.setSelection(current);
        selector.setMinimumHeight(dp(48));
        music.addView(selector,rowParams(-1,-2));
        if(current>0) body(music,tr("tracks")+" "+list[current*3+2]);
        body(music,tr("Music volume"));
        android.widget.SeekBar slider = new android.widget.SeekBar(this);
        slider.setProgress(Math.round(gain*100));
        music.addView(slider,rowParams(-1,dp(48)));
        int initial = current;
        Runnable save = () -> {
            int i=selector.getSelectedItemPosition();
            AndroidLauncherFiles.selectPack(musicRoot(), i>0?list[i*3]:"", enabled.isChecked(),slider.getProgress()/100f);
        };
        enabled.setOnCheckedChangeListener((view,value)->save.run());
        slider.setOnSeekBarChangeListener(new android.widget.SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(android.widget.SeekBar bar,int value,boolean user) { if(user) save.run(); }
            public void onStartTrackingTouch(android.widget.SeekBar bar) {}
            public void onStopTrackingTouch(android.widget.SeekBar bar) {}
        });
        onSelect(selector,i -> {
            if(i==initial) return;
            enabled.setChecked(i!=0);
            save.run();
            drawPage(false);
        });
        musicEditor(music,current>0?list[current*3]:"",names[current]);
        action(music,"Import Soundtrack Pack",()->pick(PICK_MUSIC));
        action(music,"Refresh Soundtrack Packs",()->drawPage(false));
        toggle(card(content, "Game audio"), "Mute game audio", "audio_mute", false);
        LinearLayout voice = card(content, "Voice chat");
        toggle(voice, "Enable voice", "voice", true);
        body(voice, tr("Voice volume, mute and push-to-talk are available in the game lobby."));
    }

    private void showInstallation() {
        LinearLayout installation = card(content, "Game files");
        body(installation, status());
        action(installation, "Original Game Package", () -> pick(PICK_GAME)).setEnabled(!busy);
        body(installation, documentName(GAME_URI));
        action(installation, "Title Update", () -> pick(PICK_UPDATE)).setEnabled(!busy);
        body(installation, documentName(UPDATE_URI));
        action(installation, gameState == AndroidLauncherFiles.READY ? "Verify and repair" : "Install game files", this::install)
            .setEnabled(!busy);
        installProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        installProgress.setIndeterminate(busy);
        installProgress.setVisibility(busy ? View.VISIBLE : View.GONE);
        installation.addView(installProgress, rowParams(-1, dp(12)));
        taskView = body(installation, task);
    }

    private void showUpdates() {
        LinearLayout update = card(content, "Version status");
        body(update, tr("Installed version") + " · " + updates.installedDisplayVersion());
        body(update, updateStatus.isEmpty() ? tr(updates.configured() ? "Ready to check for updates" :
            "No signed Android update channel configured.") : tr(updateStatus));
        if (updates.available()) {
            body(update, tr("Available version") + " · " + updates.availableVersion());
        }
        if (updates.progress() >= 0) {
            ProgressBar progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
            progress.setProgress(updates.progress());
            update.addView(progress, rowParams(-1, dp(12)));
        }
        toggle(update, "Automatically check for updates", "automatic_updates", true).setEnabled(updates.configured());
        action(update, "Check for updates", updates::check)
            .setEnabled(updates.configured() && !updates.busy() && !updates.blocksPlay());
        if (updates.available()) {
            action(update, "Download and install", updates::download)
                .setEnabled(!updates.busy() && !busy && !updates.blocksPlay());
            if (!updates.releaseNotes().isEmpty()) body(card(content, "Release notes"), updates.releaseNotes());
        }
    }

    private void showAbout() {
        LinearLayout logCard=card(content,"Diagnostics");
        fighterFiles(logCard, true, null, null);
        choose(logCard, "File logging", new String[]{"Off","Essential","Detailed"},
            new String[]{"off","essential","detailed"}, "log_mode",
            preferences.getBoolean("detailed_logging",true) ? "detailed" : "essential", false);
        body(logCard,tr("Applies on next launch."));
        body(logCard,tr("Off writes no project logs. The system may keep its own reports."));
        body(logCard,tr("Essential keeps failures and setup reports. Detailed also keeps session logs."));
        action(logCard,"Clean old logs",()->io.execute(()->{
            File[] files=getFilesDir().listFiles();
            if(files==null) return;
            for(File log:files) {
                if(!log.getName().matches("boot(\\.[0-9]+)?\\.log") || !log.isFile() ||
                   log.lastModified()>System.currentTimeMillis()-3600000) continue;
                boolean crash=false;
                try(java.io.BufferedReader reader=new java.io.BufferedReader(new java.io.FileReader(log))) {
                    for(String line;(line=reader.readLine())!=null;) if(line.contains("CRASH REPORT")) {crash=true;break;}
                } catch(IOException ex) {continue;}
                if(!crash) log.delete();
            }
            runOnUiThread(()->android.widget.Toast.makeText(this,tr("Cleanup complete."),0).show());
        }));
        LinearLayout thanks = card(content, "Special Thanks");
        specialThanks(thanks, "SauloB", "SSF2T-HDREMIX-RECOMPILED 0.4.0",
            "Thank you for the original native recompilation that laid the foundation for this project.",
            "https://github.com/saulob/ssf2t-hd-remix-recompiled/");
        specialThanks(thanks, "irregularthanis", "GGPO-NEXT 1.1.0",
            "Thank you for GGPO-Next and its contribution to rollback netcode and cross-platform online play.",
            "https://github.com/irregularthanis/ggpo-next/");
        LinearLayout about = card(content, "Credits");
        body(about, "HD Remix Enhanced / BTr-RJ");
        namedLink(about, "GGPO-Next 1.1.0 · irregularthanis", "https://github.com/irregularthanis/ggpo-next");
        namedLink(about, "HD Remix Enhanced", "https://github.com/BTr-RJ/HDRemixEnhanced");
        body(about, tr("Original game and trademarks belong to their respective owners."));
        body(about, tr("You must supply your own Original Game Package and Title Update."));
        action(about, "Licenses", () -> {
            try (InputStream input = getAssets().open("marquee-licenses.txt")) {
                java.io.ByteArrayOutputStream bytes = new java.io.ByteArrayOutputStream();
                byte[] buffer = new byte[8192];
                for (int count; (count = input.read(buffer)) != -1;) bytes.write(buffer, 0, count);
                new android.app.AlertDialog.Builder(this).setTitle(tr("Licenses"))
                    .setMessage(bytes.toString("UTF-8")).setPositiveButton(android.R.string.ok, null).show();
            } catch (IOException ignored) {}
        });
    }

    private void specialThanks(LinearLayout parent, String name, String project, String message, String url) {
        TextView heading = label(name, 17, GOLD);
        heading.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        heading.setPadding(0, dp(10), 0, 0);
        parent.addView(heading, rowParams(-1, -2));
        body(parent, tr(message));
        namedLink(parent, project, url);
    }

    private void showLanguage() {
        LinearLayout language = card(content, "Language");
        choose(language, "Launcher language", LANGUAGE_LABELS, LANGUAGE_KEYS, "launcher_language", "en-US", true);
        choose(language, "Game language", java.util.Arrays.copyOf(LANGUAGE_LABELS, 5),
            java.util.Arrays.copyOf(LANGUAGE_KEYS, 5), GAME_LANGUAGE, "en-US", false);
    }

    private void namedLink(LinearLayout parent, String label, String url) {
        action(parent, label, () -> {
            Intent intent = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
            try { startActivity(intent); } catch (android.content.ActivityNotFoundException ignored) {}
        });
    }

    private void pick(int request) {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.setType("*/*");
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        if(request==PICK_FIGHTERS) intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);
        startActivityForResult(intent, request);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request == MarqueeUpdates.SOURCES_REQUEST) {
            updates.installIfAllowed();
            return;
        }
        if (result != RESULT_OK || data == null) return;
        if(request==PICK_FIGHTERS) { importFighters(data); return; }
        if(data.getData()==null) return;
        Uri uri = data.getData();
        if(request==PICK_TRACK || request==SAVE_ZIP) {musicDocument(uri,request==SAVE_ZIP);return;}
        if (request == PICK_MUSIC) {
            int grants = Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION;
            importMusic(uri, "", (data.getFlags() & grants) == grants);
            return;
        }
        if (request == PICK_EOS) {
            io.execute(() -> {
                String problem = "";
                try { AndroidOnline.importConfig(this, uri); }
                catch (Exception e) { problem = tr("Invalid EOS configuration"); }
                String message = problem;
                runOnUiThread(() -> {
                    if (isDestroyed()) return;
                    drawPage(false);
                    if (!message.isEmpty()) android.widget.Toast.makeText(this, message, 0).show();
                });
            });
        } else if (request == PICK_GAME || request == PICK_UPDATE) {
            try {
                getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                preferences.edit().putString(request == PICK_GAME ? GAME_URI : UPDATE_URI, uri.toString()).apply();
                task = "";
            } catch (SecurityException e) {
                task = tr("The selected document could not be opened.");
            }
            drawPage(false);
        }
    }

    private String documentName(String key) {
        Uri uri = document(key);
        String name = uri == null ? "" : AndroidLauncherFiles.name(getContentResolver(), uri);
        return name == null || name.isEmpty() ? tr("No file selected") : name;
    }

    private Uri document(String key) {
        String value = preferences.getString(key, "");
        return value.isEmpty() ? null : Uri.parse(value);
    }

    private void checkGame() {
        io.execute(() -> {
            int state = AndroidLauncherFiles.check(gameDir().getPath(), getAssets());
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                gameState = state;
                if (page == Page.PLAY || page == Page.INSTALLATION) drawPage(false);
            });
        });
    }

    private File gameDir() { return new File(getFilesDir(), "game"); }

    private void install() {
        if (busy) return;
        final Uri original = document(GAME_URI), update = document(UPDATE_URI);
        busy = true;
        task = tr("Reading package...");
        drawPage(false);
        io.execute(() -> {
            File base = null, patch = null;
            String result;
            AndroidLauncherFiles.InstallListener listener = new AndroidLauncherFiles.InstallListener() {
                private int percent = -1;
                @Override public void phase(String phase) {
                    runOnUiThread(() -> {
                        task = phase;
                        if (taskView != null) taskView.setText(phase);
                        if (installProgress != null) installProgress.setIndeterminate(true);
                    });
                }
                @Override public boolean progress(long done, long total) {
                    if (total > 0) {
                        int value = (int) (done * 100 / total);
                        if (value != percent) {
                            percent = value;
                            runOnUiThread(() -> {
                                if (installProgress != null) {
                                    installProgress.setIndeterminate(false);
                                    installProgress.setProgress(value);
                                }
                            });
                        }
                    }
                    return !Thread.currentThread().isInterrupted();
                }
            };
            try {
                base = AndroidLauncherFiles.stage(getContentResolver(), original, getCacheDir());
                patch = AndroidLauncherFiles.stage(getContentResolver(), update, getCacheDir());
                String error = AndroidLauncherFiles.install(gameDir().getPath(), base == null ? "" : base.getPath(),
                    patch == null ? "" : patch.getPath(), listener);
                result = error == null ? tr("Installation verified") : error;
            } catch (IOException | SecurityException e) {
                // A document permission can expire while the installed files are still intact.
                String error = AndroidLauncherFiles.install(gameDir().getPath(), "", "", listener);
                result = tr(error == null ? "Installation verified" : "The selected document could not be opened.");
            } finally {
                if (base != null) base.delete();
                if (patch != null) patch.delete();
            }
            final int state = AndroidLauncherFiles.check(gameDir().getPath(), getAssets());
            final String message = result;
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                busy = false;
                task = message;
                gameState = state;
                if (page == Page.INSTALLATION || page == Page.PLAY) drawPage(false);
            });
        });
    }

    private String status() {
        switch (gameState) {
            case -1: return tr("Verifying installation...");
            case AndroidLauncherFiles.READY: return tr("Ready to play") + " · TU023";
            case AndroidLauncherFiles.NEEDS_UPDATE: return tr("Title Update #1 required") + " · TU023";
            case AndroidLauncherFiles.INVALID: return tr("Unsupported game files");
            default: return tr("Game files missing");
        }
    }

    private void play(boolean social) {
        if (updates.blocksPlay()) {
            open(Page.UPDATES, false);
            return;
        }
        if (busy || openingGame || gameState != AndroidLauncherFiles.READY) return;
        Intent game = new Intent(this, MainActivity.class);
        // The launcher can be brought forward while the SDL activity is still
        // alive behind it. Resume that instance: a second SDL onCreate would
        // hit SDL's recreation guard and terminate the existing game process.
        game.addFlags(Intent.FLAG_ACTIVITY_REORDER_TO_FRONT | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        game.putExtra(OPEN_SOCIAL, social);
        openingGame = true;
        startActivity(game);
    }

    private String accountStatus() {
        if (AndroidOnline.connected()) {
            String account = AndroidOnline.account(this);
            return account.isEmpty() ? tr("Connected") : tr("Connected") + " · " + account;
        }
        return tr(EosBridgeHost.isRunning() ? "Connecting..." : "Not connected");
    }

    private void updateAccount() {
        if (accountView != null) accountView.setText(accountStatus());
    }

    private void watchAccount() {
        if (watchingAccount) return;
        watchingAccount = true;
        handler.postDelayed(() -> {
            watchingAccount = false;
            if (page != Page.ONLINE) return;
            if (AndroidOnline.connected()) {
                if (accountView != null && !accountView.getText().toString().equals(accountStatus())) drawPage(false);
            } else {
                updateAccount();
                if (EosBridgeHost.isRunning()) watchAccount();
            }
        }, 650);
    }

    private LinearLayout column() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        return layout;
    }

    private LinearLayout card(LinearLayout parent, String title) {
        LinearLayout card = column();
        card.setPadding(dp(14), dp(10), dp(14), dp(12));
        card.setBackground(shape(PANEL, BORDER));
        LinearLayout.LayoutParams layout = rowParams(-1, -2);
        layout.bottomMargin = dp(10);
        parent.addView(card, layout);
        TextView label = label(tr(title), 17, GOLD);
        label.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        card.addView(label, rowParams(-1, -2));
        return card;
    }

    private void withHeading(LinearLayout parent, String heading) {
        TextView view = label(heading, 23, TEXT);
        view.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        view.setPadding(0, 0, 0, dp(7));
        parent.addView(view, rowParams(-1, -2));
    }

    private TextView body(LinearLayout parent, String text) {
        TextView view = label(text, 15, MUTED);
        view.setPadding(0, dp(4), 0, dp(4));
        parent.addView(view, rowParams(-1, -2));
        return view;
    }

    private TextView label(String text, int size, int color) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        view.setTextColor(color);
        return view;
    }

    private Button action(LinearLayout parent, String label, Runnable task) {
        Button button = new Button(this);
        button.setAllCaps(false);
        button.setText(tr(label));
        button.setTextColor(TEXT);
        button.setTextSize(15);
        button.setMinHeight(dp(48));
        button.setPadding(dp(12), dp(4), dp(12), dp(4));
        button.setBackground(buttonBackground(0xff49303d, BORDER));
        LinearLayout.LayoutParams params = rowParams(-1, -2);
        params.topMargin = dp(5);
        parent.addView(button, params);
        button.setOnClickListener(view -> task.run());
        return button;
    }

    private Switch toggle(LinearLayout parent, String label, String key, boolean fallback) {
        Switch control = new Switch(this);
        control.setMinHeight(dp(48));
        control.setText(tr(label));
        control.setTextColor(TEXT);
        control.setChecked(preferences.getBoolean(key, fallback));
        control.setOnCheckedChangeListener((view, value) -> preferences.edit().putBoolean(key, value).apply());
        parent.addView(control, rowParams(-1, -2));
        return control;
    }

    private void choose(LinearLayout parent, String label, String[] names, String[] values,
                        String key, String fallback, boolean language) {
        body(parent, tr(label));
        Spinner spinner = new Spinner(this);
        spinner.setMinimumHeight(dp(48));
        String[] captions = java.util.Arrays.stream(names).map(this::tr).toArray(String[]::new);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, captions);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinner.setAdapter(adapter);
        String current = preferences.getString(key, fallback);
        spinner.setSelection(Math.max(0, java.util.Arrays.asList(values).indexOf(current)));
        parent.addView(spinner, rowParams(-1, -2));
        onSelect(spinner, index -> {
            if (current.equals(values[index]) && !preferences.contains(key)) return;
            String previous = preferences.getString(key, fallback);
            if (previous.equals(values[index])) return;
            preferences.edit().putString(key, values[index]).apply();
            if (language) {
                AndroidLauncherFiles.setLanguage(values[index]);
                drawPage(false);
            }
        });
    }

    private static void onSelect(Spinner spinner, Consumer<Integer> change) {
        spinner.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override public void onItemSelected(android.widget.AdapterView<?> parent, View view, int i, long id) {
                change.accept(i);
            }
            @Override public void onNothingSelected(android.widget.AdapterView<?> parent) {}
        });
    }

    private GradientDrawable shape(int fill, int stroke) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(fill);
        shape.setStroke(dp(1), stroke);
        shape.setCornerRadius(dp(3));
        return shape;
    }

    private StateListDrawable buttonBackground(int fill, int border) {
        StateListDrawable background = new StateListDrawable();
        background.addState(new int[]{-android.R.attr.state_enabled}, shape(0xff221d27, 0xff302736));
        background.addState(new int[]{android.R.attr.state_pressed}, shape(0xff74533d, GOLD));
        background.addState(new int[]{android.R.attr.state_focused}, shape(0xff584233, GOLD));
        background.addState(new int[0], shape(fill, border));
        return background;
    }

    private int dp(int value) { return Math.round(getResources().getDisplayMetrics().density * value); }
    private String tr(String text) { return AndroidLauncherFiles.translate(text); }
    private static LinearLayout.LayoutParams rowParams(int width, int height) { return new LinearLayout.LayoutParams(width, height); }

    @Override public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        if (key == KeyEvent.KEYCODE_BUTTON_L1 || key == KeyEvent.KEYCODE_BUTTON_R1) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                int next = page.ordinal() + (key == KeyEvent.KEYCODE_BUTTON_R1 ? 1 : -1);
                open(Page.values()[Math.floorMod(next, Page.values().length)], true);
            }
            return true;
        }
        if (key == KeyEvent.KEYCODE_BUTTON_START) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) play(false);
            return true;
        }
        if (key == KeyEvent.KEYCODE_BUTTON_A || key == KeyEvent.KEYCODE_BUTTON_B) {
            if (event.getAction() == KeyEvent.ACTION_UP) {
                if (key == KeyEvent.KEYCODE_BUTTON_B) onBackPressed();
                else if (getCurrentFocus() != null) getCurrentFocus().performClick();
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override public void onBackPressed() {
        if (busy) return;
        if (page == Page.PLAY) super.onBackPressed();
        else open(Page.PLAY, false);
    }
}
