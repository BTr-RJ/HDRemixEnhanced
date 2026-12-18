// Native Windows setup entry point. The build and its progress protocol are shared with RecompLauncher.
using System;
using System.Collections.Generic;
using System.Diagnostics;
#if !HEADLESS
using System.Drawing;
using System.Globalization;
#endif
using System.IO;
using System.Text.RegularExpressions;
#if !HEADLESS
using System.Threading.Tasks;
using System.Windows.Forms;
#endif

static class EnhancedBootstrap
{
#if HEADLESS
    static readonly string Kit = Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, ".."));
#else
    static readonly string Kit = AppDomain.CurrentDomain.BaseDirectory;
    static readonly string DefaultData = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                                                      "BTr-RJ", "HDRemixEnhanced");
#endif

    [STAThread]
    static int Main(string[] args)
    {
        try {
            if (args.Length != 0) {
                string data = Argument(args, "install");
                if (data == null) throw new InvalidOperationException("An installation directory is required.");
                if (args[0] == "--prepare") {
                    return Build(data, Argument(args, "game"), Argument(args, "title-update"), Console.WriteLine);
                }
                if (args[0] == "--play") {
                    Play(data);
                    return 0;
                }
                return 2;
            }
#if HEADLESS
            return 2;
#else
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new SetupWindow());
            return 0;
#endif
        } catch (Exception e) {
            if (args.Length != 0) Console.Error.WriteLine(e.Message);
#if !HEADLESS
            else MessageBox.Show(e.Message, "HD Remix Enhanced", MessageBoxButtons.OK, MessageBoxIcon.Error);
#endif
            return 1;
        }
    }

    static string Argument(string[] args, string key)
    {
        string flag = "--" + key;
        for (int i = 1; i < args.Length; i++) {
            if (args[i].StartsWith(flag + "=", StringComparison.Ordinal)) return args[i].Substring(flag.Length + 1);
            if (args[i] == flag && i + 1 < args.Length) return args[i + 1];
        }
        return null;
    }

    static string Quote(string value)
    {
        if (value.Contains("\"")) throw new ArgumentException("A path cannot contain double quotes.");
        return "\"" + Regex.Replace(value, @"\\+$", "$0$0") + "\"";
    }

    static int Build(string data, string game, string titleUpdate, Action<string> output)
    {
        string shell = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System),
                                    "WindowsPowerShell", "v1.0", "powershell.exe");
        var args = new List<string> { "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
            Quote(Path.Combine(Kit, "build-local.ps1")), "-DataRoot", Quote(data) };
#if !HEADLESS
        args.Add("-AllowToolInstall");
#else
        args.Add("-ManagedSetup");
#endif
        if (!String.IsNullOrWhiteSpace(game)) { args.Add("-GamePackage"); args.Add(Quote(game)); }
        if (!String.IsNullOrWhiteSpace(titleUpdate)) { args.Add("-TitleUpdate"); args.Add(Quote(titleUpdate)); }
        var start = new ProcessStartInfo(shell, String.Join(" ", args)) {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true,
            RedirectStandardError = true, WorkingDirectory = Kit
        };
        using (var process = new Process { StartInfo = start }) {
            process.OutputDataReceived += (sender, e) => { if (e.Data != null) output(e.Data); };
            process.ErrorDataReceived += (sender, e) => { if (e.Data != null) output(e.Data); };
            process.Start();
            process.BeginOutputReadLine();
            process.BeginErrorReadLine();
            process.WaitForExit();
            return process.ExitCode;
        }
    }

    static string ActiveProgram(string data)
    {
        string runtime = Path.Combine(data, "runtime");
        string pointer = Path.Combine(runtime, "active");
        if (!File.Exists(pointer)) return null;
        string slot = File.ReadAllText(pointer).Trim();
        if (!Regex.IsMatch(slot, @"\A[a-f0-9]{32}\z")) return null;
        string path = Path.Combine(runtime, slot, "ssf2t_hd_remix.exe");
        return File.Exists(path) ? path : null;
    }

    static void Play(string data)
    {
        string executable = ActiveProgram(data);
        if (executable == null) throw new InvalidOperationException("Install or resume the game first.");
        string args = Quote("--game_data_root=" + Path.Combine(data, "game")) + " " +
                      Quote("--user_data_root=" + Path.Combine(data, "user"));
        Process.Start(new ProcessStartInfo(executable, args) {
            UseShellExecute = false, WorkingDirectory = Path.GetDirectoryName(executable)
        });
    }

#if !HEADLESS
    sealed class SetupWindow : Form
    {
        readonly TextBox game = new TextBox { ReadOnly = true, Dock = DockStyle.Fill };
        readonly TextBox update = new TextBox { ReadOnly = true, Dock = DockStyle.Fill };
        readonly TextBox log = new TextBox { Multiline = true, ReadOnly = true, Dock = DockStyle.Fill,
                                             ScrollBars = ScrollBars.Vertical };
        readonly ProgressBar progress = new ProgressBar { Dock = DockStyle.Fill };
        readonly Label status = new Label { AutoSize = true, Text = "Choose your original Xbox Live Arcade package and Title Update #1." };
        readonly Button install = new Button { AutoSize = true, Text = "Install or resume" };
        readonly Button play = new Button { AutoSize = true, Text = "Play" };
        bool working;

        public SetupWindow()
        {
            Text = "HD Remix Enhanced Setup";
            ClientSize = new Size(710, 390);
            MinimumSize = new Size(580, 345);
            StartPosition = FormStartPosition.CenterScreen;
            AutoScaleMode = AutoScaleMode.Dpi;
            var grid = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(16), ColumnCount = 3, RowCount = 6 };
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            grid.ColumnStyles.Add(new ColumnStyle(SizeType.AutoSize));
            for (int i = 0; i < 3; i++) grid.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            grid.RowStyles.Add(new RowStyle(SizeType.Absolute, 24));
            grid.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            grid.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            AddPicker(grid, 0, "Original Game Package", game);
            AddPicker(grid, 1, "Title Update", update);
            grid.Controls.Add(status, 0, 2); grid.SetColumnSpan(status, 3);
            grid.Controls.Add(progress, 0, 3); grid.SetColumnSpan(progress, 3);
            grid.Controls.Add(log, 0, 4); grid.SetColumnSpan(log, 3);
            var actions = new FlowLayoutPanel { AutoSize = true, Dock = DockStyle.Fill };
            actions.Controls.Add(install); actions.Controls.Add(play);
            grid.Controls.Add(actions, 0, 5); grid.SetColumnSpan(actions, 3);
            Controls.Add(grid);
            play.Enabled = ActiveProgram(DefaultData) != null;
            play.Click += (sender, e) => {
                try { Play(DefaultData); Close(); }
                catch (Exception ex) { status.Text = ex.Message; }
            };
            install.Click += async (sender, e) => await Install();
            FormClosing += (sender, e) => { if (working) e.Cancel = true; };
        }

        void AddPicker(TableLayoutPanel grid, int row, string label, TextBox field)
        {
            var pick = new Button { AutoSize = true, Text = "Choose file" };
            pick.Click += (sender, e) => {
                if (working) return;
                using (var chooser = new OpenFileDialog { Title = label, Filter = "All files|*.*", CheckFileExists = true }) {
                    if (chooser.ShowDialog(this) == DialogResult.OK) field.Text = chooser.FileName;
                }
            };
            grid.Controls.Add(new Label { AutoSize = true, Text = label, Anchor = AnchorStyles.Left }, 0, row);
            grid.Controls.Add(field, 1, row);
            grid.Controls.Add(pick, 2, row);
        }

        async Task Install()
        {
            string original = game.Text, titleUpdate = update.Text;
            working = true;
            install.Enabled = play.Enabled = false;
            try {
                int result = await Task.Run(() => Build(DefaultData, original, titleUpdate, Receive));
                status.Text = result == 0 ? "Build ready. Choose Play." : "Setup paused. Check the message below and choose Install or resume.";
            } catch (Exception e) {
                status.Text = e.Message;
            } finally {
                working = false;
                install.Enabled = true;
                play.Enabled = ActiveProgram(DefaultData) != null;
            }
        }

        void Receive(string line)
        {
            BeginInvoke(new Action(() => {
                Match match = Regex.Match(line, @"^progress ([\d.]+) (.+)$");
                double fraction;
                if (match.Success && Double.TryParse(match.Groups[1].Value, NumberStyles.AllowDecimalPoint,
                                                      CultureInfo.InvariantCulture, out fraction)) {
                    progress.Value = Math.Max(0, Math.Min(100, (int)(fraction * 100)));
                    status.Text = match.Groups[2].Value;
                } else {
                    log.AppendText(line + Environment.NewLine);
                }
            }));
        }
    }
#endif
}
