// Auto Audio suite installer (product 3.2.2): one program, AutoAudio_<version>.exe, that carries the
// three VST3 plugins and puts them in the VST3 folder. One window, no wizard: three rows (one per
// plugin, each with its mark and a switch), the destination, one button. Pressing it fills the
// rows in one after the other. The same program removes the suite again (Apps > Installed apps,
// or --uninstall).
//
// Its look is the suite's design system (UI/src/system/tokens.css): graphite surfaces, one accent
// per product, the platform's Segoe UI Variable. The values live in the XAML below and in Theme;
// change them together with the tokens.
//
// Built with the C# compiler that ships with Windows (.NET Framework 4.x, WPF); see
// build-installer.ps1. The plugins travel inside the program as one zip (resource "payload.zip").
//
//   AutoAudio_3.2.2.exe                         the window
//   AutoAudio_3.2.2.exe --silent [--dest <folder>] [--pick 101] [--no-register] [--log <file>]   no window; exit code 0 = done
//   AutoAudio_3.2.2.exe --uninstall [--silent]  remove what was installed
//   AutoAudio_3.2.2.exe --shot <png> [--state ready|working|done|error|remove]    draw the window into a picture and exit
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Principal;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using Microsoft.Win32;

[assembly: AssemblyTitle("Auto Audio")]
[assembly: AssemblyProduct("Auto Audio")]
[assembly: AssemblyCompany("Auto Audio")]
[assembly: AssemblyDescription("Installs Auto Mixer, Auto Master and Auto Compose (VST3)")]

sealed class Plugin
{
    public string Name, Folder, Line, Legacy;
    public Color Accent;
    public string Mark, Dots; // the product's mark on a 20 px grid: stroked lines, filled dots
    public long Bytes;
    public Plugin(string name, string line, Color accent, string mark, string dots, string legacy)
    {
        Name = name; Folder = name + ".vst3"; Line = line; Accent = accent; Mark = mark; Dots = dots;
        Legacy = legacy == null ? null : legacy + ".vst3";
    }
}

// The suite's colours and marks (UI/src/system/tokens.css and components.jsx, ProductMark).
static class Theme
{
    public static readonly Color Mixer = Color.FromRgb(0x63, 0xCF, 0xE0), Master = Color.FromRgb(0xA9, 0x9C, 0xF7), Compose = Color.FromRgb(0xF2, 0xB4, 0x5E);
    public const string MixerMark = "M3,8.5 V11.5 M6.5,5.5 V14.5 M10,2.5 V17.5 M13.5,6.5 V13.5 M17,9 V11";
    public const string MasterMark = "M3,4 H17 M4.5,11 V16 M8.2,8 V16 M11.8,8 V16 M15.5,11 V16";
    public const string ComposeMark = "M5.2,14.4 C9.6,14.4 9.2,5.6 14.8,5.6";
    public const string ComposeDots = "M1.7,14.4 a1.9,1.9 0 1,0 3.8,0 a1.9,1.9 0 1,0 -3.8,0 Z M14.5,5.6 a1.9,1.9 0 1,0 3.8,0 a1.9,1.9 0 1,0 -3.8,0 Z";
    public static SolidColorBrush Tint(Color c, double alpha) { var b = new SolidColorBrush(Color.FromArgb((byte)Math.Round(alpha * 255), c.R, c.G, c.B)); b.Freeze(); return b; }
}

static class Suite
{
    public static readonly string Version = typeof(Suite).Assembly.GetName().Version.ToString(3);
    public const string RegistryKey = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\AutoAudio";
    public static readonly Plugin[] Plugins = {
        new Plugin("Auto Mixer", "Mixes a track by itself: vocal mixing and instrument mixing.", Theme.Mixer, Theme.MixerMark, null, null),
        new Plugin("Auto Master", "Finishes the stereo mix to a loudness goal it works out from the song.", Theme.Master, Theme.MasterMark, null, null),
        // Auto Compose was called Note Bend until 2.4.0. It is the same plugin to a host (same plugin id), so the
        // bundle under the old name is taken away when this one goes in: two copies would be one plugin found twice.
        new Plugin("Auto Compose", "A piano roll with chords, progressions and drawn pitch bends, sent as MIDI to an instrument.", Theme.Compose, Theme.ComposeMark, Theme.ComposeDots, "Note Bend"),
    };
    public static string DefaultFolder { get { return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFiles), "VST3"); } }
    public static string KeptCopy { get { return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), "Auto Audio", "AutoAudio_Setup.exe"); } }

    static Stream Payload()
    {
        var s = typeof(Suite).Assembly.GetManifestResourceStream("payload.zip");
        if (s == null) throw new InvalidOperationException("This copy of the installer carries no plugins.");
        return s;
    }
    static string Clean(string entry) { return entry.Replace('\\', '/'); }
    public static void Measure()
    {
        using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read))
            foreach (var p in Plugins)
                p.Bytes = zip.Entries.Where(e => Clean(e.FullName).StartsWith(p.Folder + "/", StringComparison.OrdinalIgnoreCase)).Sum(e => e.Length);
    }
    // A folder the plugins can go to: a full path on a drive that exists. Nothing is created here.
    public static bool ValidFolder(string folder)
    {
        try
        {
            if (string.IsNullOrWhiteSpace(folder) || folder.IndexOfAny(System.IO.Path.GetInvalidPathChars()) >= 0 || !System.IO.Path.IsPathRooted(folder)) return false;
            var root = System.IO.Path.GetPathRoot(System.IO.Path.GetFullPath(folder));
            return !string.IsNullOrEmpty(root) && Directory.Exists(root);
        }
        catch { return false; }
    }
    public static bool Elevated
    {
        get { try { using (var id = WindowsIdentity.GetCurrent()) return new WindowsPrincipal(id).IsInRole(WindowsBuiltInRole.Administrator); } catch { return false; } }
    }
    // True when Windows will ask for permission before this program may write to the folder
    // (told from where the folder is; nothing is written to find out).
    public static bool NeedsPermission(string folder)
    {
        if (Elevated) return false;
        try
        {
            var full = System.IO.Path.GetFullPath(folder);
            foreach (var f in new[] { Environment.SpecialFolder.ProgramFiles, Environment.SpecialFolder.ProgramFilesX86, Environment.SpecialFolder.CommonProgramFiles, Environment.SpecialFolder.CommonProgramFilesX86, Environment.SpecialFolder.Windows })
            {
                var guarded = Environment.GetFolderPath(f);
                if (guarded.Length > 0 && full.StartsWith(guarded, StringComparison.OrdinalIgnoreCase)) return true;
            }
        }
        catch { }
        return false;
    }
    public static bool CanWrite(string folder)
    {
        try
        {
            Directory.CreateDirectory(folder);
            var probe = System.IO.Path.Combine(folder, ".autoaudio-" + Guid.NewGuid().ToString("N"));
            File.WriteAllText(probe, "");
            File.Delete(probe);
            return true;
        }
        catch { return false; }
    }
    public static bool Present(Plugin p, string folder)
    {
        try { return Directory.Exists(System.IO.Path.Combine(folder, p.Folder)); } catch { return false; }
    }
    public static bool LegacyPresent(Plugin p, string folder)
    {
        try { return p.Legacy != null && Directory.Exists(System.IO.Path.Combine(folder, p.Legacy)); } catch { return false; }
    }
    // Puts one plugin into `folder`. The bundle is written beside its place under another name and
    // swapped in when it is complete, so a failure leaves the copy that was there untouched.
    public static void Install(Plugin p, string folder, Action<double> progress)
    {
        var target = System.IO.Path.Combine(folder, p.Folder);
        var fresh = target + ".new-" + Guid.NewGuid().ToString("N").Substring(0, 6);
        try
        {
            using (var zip = new ZipArchive(Payload(), ZipArchiveMode.Read))
            {
                var entries = zip.Entries.Where(e => Clean(e.FullName).StartsWith(p.Folder + "/", StringComparison.OrdinalIgnoreCase) && e.Length > 0).ToList();
                if (entries.Count == 0) throw new InvalidOperationException(p.Name + " is missing from this installer.");
                long total = Math.Max(1, entries.Sum(e => e.Length)), done = 0;
                var buffer = new byte[1 << 16];
                foreach (var e in entries)
                {
                    var relative = Clean(e.FullName).Substring(p.Folder.Length + 1);
                    if (relative.Contains("..")) continue;
                    var file = System.IO.Path.Combine(fresh, relative.Replace('/', System.IO.Path.DirectorySeparatorChar));
                    Directory.CreateDirectory(System.IO.Path.GetDirectoryName(file));
                    using (var from = e.Open())
                    using (var to = File.Create(file))
                    {
                        int n;
                        while ((n = from.Read(buffer, 0, buffer.Length)) > 0)
                        {
                            to.Write(buffer, 0, n);
                            done += n;
                            if (progress != null) progress(done / (double)total);
                        }
                    }
                }
            }
            // The bundle under the plugin's earlier name goes first: it fails while a host has it loaded, and
            // then nothing has changed yet.
            var legacy = p.Legacy == null ? null : System.IO.Path.Combine(folder, p.Legacy);
            string legacyAside = null;
            if (legacy != null && Directory.Exists(legacy))
            {
                legacyAside = legacy + ".old-" + Guid.NewGuid().ToString("N").Substring(0, 6);
                Directory.Move(legacy, legacyAside);
            }
            try
            {
                if (Directory.Exists(target))
                {
                    var old = target + ".old-" + Guid.NewGuid().ToString("N").Substring(0, 6);
                    Directory.Move(target, old); // fails while a host has the plugin loaded: nothing has changed yet
                    Directory.Move(fresh, target);
                    try { Directory.Delete(old, true); } catch { }
                }
                else Directory.Move(fresh, target);
            }
            catch
            {
                if (legacyAside != null) try { Directory.Move(legacyAside, legacy); } catch { }
                throw;
            }
            if (legacyAside != null) try { Directory.Delete(legacyAside, true); } catch { }
        }
        catch
        {
            try { if (Directory.Exists(fresh)) Directory.Delete(fresh, true); } catch { }
            throw;
        }
    }
    public static void Remove(Plugin p, string folder)
    {
        var target = System.IO.Path.Combine(folder, p.Folder);
        if (Directory.Exists(target)) Directory.Delete(target, true);
        if (p.Legacy != null)
        {
            var legacy = System.IO.Path.Combine(folder, p.Legacy);
            if (Directory.Exists(legacy)) Directory.Delete(legacy, true);
        }
    }
    public static string Explain(Exception e)
    {
        if (e is UnauthorizedAccessException || e is IOException)
            return "In use or protected. Close your DAW and try again.";
        return e.Message;
    }
    public static void Register(string folder)
    {
        try
        {
            var self = Process.GetCurrentProcess().MainModule.FileName;
            Directory.CreateDirectory(System.IO.Path.GetDirectoryName(KeptCopy));
            if (!string.Equals(self, KeptCopy, StringComparison.OrdinalIgnoreCase)) File.Copy(self, KeptCopy, true);
            using (var key = Registry.LocalMachine.CreateSubKey(RegistryKey))
            {
                key.SetValue("DisplayName", "Auto Audio (Auto Mixer, Auto Master, Auto Compose)");
                key.SetValue("DisplayVersion", Version);
                key.SetValue("Publisher", "Auto Audio");
                key.SetValue("InstallLocation", folder);
                key.SetValue("DisplayIcon", KeptCopy);
                key.SetValue("UninstallString", "\"" + KeptCopy + "\" --uninstall");
                key.SetValue("QuietUninstallString", "\"" + KeptCopy + "\" --uninstall --silent");
                key.SetValue("NoModify", 1, RegistryValueKind.DWord);
                key.SetValue("NoRepair", 1, RegistryValueKind.DWord);
                key.SetValue("EstimatedSize", (int)(Plugins.Sum(p => p.Bytes) / 1024), RegistryValueKind.DWord);
            }
        }
        catch { } // the plugins are in place; only the entry under Installed apps is missing
    }
    public static string RegisteredFolder()
    {
        try { using (var key = Registry.LocalMachine.OpenSubKey(RegistryKey)) return key == null ? null : key.GetValue("InstallLocation") as string; }
        catch { return null; }
    }
    public static void Unregister()
    {
        try { Registry.LocalMachine.DeleteSubKeyTree(RegistryKey, false); } catch { }
        try
        {
            // The kept copy cannot delete itself while it runs: a command prompt does it a moment later.
            if (File.Exists(KeptCopy))
                Process.Start(new ProcessStartInfo("cmd.exe", "/c ping -n 3 127.0.0.1 >nul & del /q \"" + KeptCopy + "\" & rmdir \"" + System.IO.Path.GetDirectoryName(KeptCopy) + "\"") { CreateNoWindow = true, UseShellExecute = false });
        }
        catch { }
    }
}

static class Program
{
    [STAThread]
    static int Main(string[] args)
    {
        Func<string, string> value = name => { int i = Array.IndexOf(args, name); return i >= 0 && i + 1 < args.Length ? args[i + 1] : null; };
        bool silent = args.Contains("--silent"), uninstall = args.Contains("--uninstall");
        var folder = value("--dest") ?? (uninstall ? Suite.RegisteredFolder() : null) ?? Suite.DefaultFolder;
        var pick = value("--pick") ?? "111";
        try { Suite.Measure(); } catch (Exception e) { if (!silent) MessageBox.Show(e.Message, "Auto Audio"); return 2; }
        if (silent)
        {
            try
            {
                if (!Suite.ValidFolder(folder)) throw new DirectoryNotFoundException("Not a folder on this computer: " + folder);
                for (int i = 0; i < Suite.Plugins.Length; i++)
                {
                    if (i < pick.Length && pick[i] == '0') continue;
                    if (uninstall) Suite.Remove(Suite.Plugins[i], folder); else Suite.Install(Suite.Plugins[i], folder, null);
                }
                // --no-register leaves Installed apps alone in both directions (a copy put in a folder of its own, a test).
                if (!args.Contains("--no-register")) { if (uninstall) Suite.Unregister(); else Suite.Register(folder); }
                return 0;
            }
            catch (Exception e)
            {
                var log = value("--log");
                if (log != null) try { File.WriteAllText(log, e.ToString()); } catch { }
                return 1;
            }
        }
        var app = new Application { ShutdownMode = ShutdownMode.OnMainWindowClose };
        var shell = new Shell(folder, pick, uninstall, args.Contains("--go"), value("--shot"), value("--state") ?? "ready") { Register = !args.Contains("--no-register") };
        var at = value("--at");
        if (at != null)
        {
            var xy = at.Split(',');
            double x, y;
            if (xy.Length == 2 && double.TryParse(xy[0], out x) && double.TryParse(xy[1], out y)) { shell.WindowStartupLocation = WindowStartupLocation.Manual; shell.Left = x; shell.Top = y; }
        }
        app.Run(shell);
        return shell.Failed ? 1 : 0;
    }
}

sealed class Shell : Window
{
    const string Xaml = @"
<Border xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'
        Margin='20' CornerRadius='14' Background='#0D0E10' BorderBrush='#24FFFFFF' BorderThickness='1' SnapsToDevicePixels='True'>
  <Border.Effect><DropShadowEffect BlurRadius='32' ShadowDepth='10' Direction='270' Opacity='.6' Color='#000000'/></Border.Effect>
  <Border.Resources>
    <SolidColorBrush x:Key='Text' Color='#EDEEF0'/><SolidColorBrush x:Key='Text2' Color='#A8ACB3'/><SolidColorBrush x:Key='Text3' Color='#868C95'/>
    <SolidColorBrush x:Key='Line' Color='#12FFFFFF'/><SolidColorBrush x:Key='Line2' Color='#1FFFFFFF'/><SolidColorBrush x:Key='Line3' Color='#33FFFFFF'/>
    <SolidColorBrush x:Key='Surface' Color='#15171A'/><SolidColorBrush x:Key='Raised' Color='#24282D'/><SolidColorBrush x:Key='Well' Color='#090A0C'/>
    <SolidColorBrush x:Key='Ok' Color='#62D0A0'/><SolidColorBrush x:Key='Warn' Color='#E9B866'/><SolidColorBrush x:Key='Bad' Color='#EC6E6A'/><SolidColorBrush x:Key='Focus' Color='#63CFE0'/>
    <!-- The switch takes its colour from the row it stands in (Foreground = the product's accent). -->
    <Style x:Key='Switch' TargetType='ToggleButton'>
      <Setter Property='Width' Value='38'/><Setter Property='Height' Value='22'/><Setter Property='Cursor' Value='Hand'/><Setter Property='FocusVisualStyle' Value='{x:Null}'/>
      <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='ToggleButton'>
        <Grid>
          <Border x:Name='Track' CornerRadius='11' Background='#24282D' BorderBrush='#1FFFFFFF' BorderThickness='1'/>
          <Border x:Name='Tint' CornerRadius='11' Background='{TemplateBinding Foreground}' Opacity='0'/>
          <Border x:Name='Ring' CornerRadius='13' Margin='-3' BorderBrush='#63CFE0' BorderThickness='2' Opacity='0'/>
          <Ellipse x:Name='Thumb' Width='14' Height='14' Fill='#868C95' HorizontalAlignment='Left' Margin='4,0,0,0'><Ellipse.RenderTransform><TranslateTransform x:Name='Slide' X='0'/></Ellipse.RenderTransform></Ellipse>
        </Grid>
        <ControlTemplate.Triggers>
          <Trigger Property='IsChecked' Value='True'>
            <Setter TargetName='Tint' Property='Opacity' Value='.3'/><Setter TargetName='Thumb' Property='Fill' Value='{Binding Foreground, RelativeSource={RelativeSource TemplatedParent}}'/>
            <Trigger.EnterActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Slide' Storyboard.TargetProperty='X' To='16' Duration='0:0:0.16'><DoubleAnimation.EasingFunction><CubicEase EasingMode='EaseOut'/></DoubleAnimation.EasingFunction></DoubleAnimation></Storyboard></BeginStoryboard></Trigger.EnterActions>
            <Trigger.ExitActions><BeginStoryboard><Storyboard><DoubleAnimation Storyboard.TargetName='Slide' Storyboard.TargetProperty='X' To='0' Duration='0:0:0.16'><DoubleAnimation.EasingFunction><CubicEase EasingMode='EaseOut'/></DoubleAnimation.EasingFunction></DoubleAnimation></Storyboard></BeginStoryboard></Trigger.ExitActions>
          </Trigger>
          <Trigger Property='IsMouseOver' Value='True'><Setter TargetName='Track' Property='BorderBrush' Value='#33FFFFFF'/></Trigger>
          <Trigger Property='IsKeyboardFocused' Value='True'><Setter TargetName='Ring' Property='Opacity' Value='1'/></Trigger>
          <Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.45'/></Trigger>
        </ControlTemplate.Triggers>
      </ControlTemplate></Setter.Value></Setter>
    </Style>
    <!-- The one action: light on graphite, so it belongs to the suite and to none of the three products. -->
    <Style x:Key='Primary' TargetType='Button'>
      <Setter Property='Height' Value='42'/><Setter Property='MinWidth' Value='190'/><Setter Property='Cursor' Value='Hand'/><Setter Property='FontSize' Value='14'/><Setter Property='FontWeight' Value='SemiBold'/><Setter Property='Foreground' Value='#0D0E10'/><Setter Property='FocusVisualStyle' Value='{x:Null}'/>
      <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'>
        <Grid>
          <Border x:Name='Ring' CornerRadius='11' Margin='-3' BorderBrush='#63CFE0' BorderThickness='2' Opacity='0'/>
          <Border x:Name='Face' CornerRadius='8' Background='#EDEEF0'><ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' Margin='22,0'/></Border>
        </Grid>
        <ControlTemplate.Triggers>
          <Trigger Property='IsMouseOver' Value='True'><Setter TargetName='Face' Property='Background' Value='#FFFFFF'/></Trigger>
          <Trigger Property='IsPressed' Value='True'><Setter TargetName='Face' Property='Background' Value='#C9CCD1'/></Trigger>
          <Trigger Property='IsKeyboardFocused' Value='True'><Setter TargetName='Ring' Property='Opacity' Value='1'/></Trigger>
          <Trigger Property='IsEnabled' Value='False'><Setter TargetName='Face' Property='Opacity' Value='.35'/></Trigger>
        </ControlTemplate.Triggers>
      </ControlTemplate></Setter.Value></Setter>
    </Style>
    <Style x:Key='Quiet' TargetType='Button'>
      <Setter Property='Height' Value='42'/><Setter Property='Cursor' Value='Hand'/><Setter Property='FontSize' Value='13'/><Setter Property='Foreground' Value='#EDEEF0'/><Setter Property='FocusVisualStyle' Value='{x:Null}'/>
      <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'>
        <Border x:Name='Face' CornerRadius='8' Background='#15171A' BorderBrush='#1FFFFFFF' BorderThickness='1'><ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' Margin='16,0'/></Border>
        <ControlTemplate.Triggers>
          <Trigger Property='IsMouseOver' Value='True'><Setter TargetName='Face' Property='Background' Value='#24282D'/><Setter TargetName='Face' Property='BorderBrush' Value='#33FFFFFF'/></Trigger>
          <Trigger Property='IsPressed' Value='True'><Setter TargetName='Face' Property='Background' Value='#2D3238'/></Trigger>
          <Trigger Property='IsKeyboardFocused' Value='True'><Setter TargetName='Face' Property='BorderBrush' Value='#63CFE0'/></Trigger>
          <Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.4'/></Trigger>
        </ControlTemplate.Triggers>
      </ControlTemplate></Setter.Value></Setter>
    </Style>
    <Style x:Key='Close' TargetType='Button'>
      <Setter Property='Width' Value='32'/><Setter Property='Height' Value='32'/><Setter Property='Cursor' Value='Hand'/><Setter Property='FocusVisualStyle' Value='{x:Null}'/><Setter Property='ToolTip' Value='Close'/>
      <Setter Property='Template'><Setter.Value><ControlTemplate TargetType='Button'>
        <Border x:Name='Face' CornerRadius='8' Background='Transparent' BorderBrush='Transparent' BorderThickness='1'><Path Data='M0,0 L10,10 M10,0 L0,10' Stroke='#A8ACB3' StrokeThickness='1.6' StrokeStartLineCap='Round' StrokeEndLineCap='Round' HorizontalAlignment='Center' VerticalAlignment='Center'/></Border>
        <ControlTemplate.Triggers>
          <Trigger Property='IsMouseOver' Value='True'><Setter TargetName='Face' Property='Background' Value='#24282D'/></Trigger>
          <Trigger Property='IsKeyboardFocused' Value='True'><Setter TargetName='Face' Property='BorderBrush' Value='#63CFE0'/></Trigger>
          <Trigger Property='IsEnabled' Value='False'><Setter Property='Opacity' Value='.35'/></Trigger>
        </ControlTemplate.Triggers>
      </ControlTemplate></Setter.Value></Setter>
    </Style>
  </Border.Resources>
  <Grid>
    <Grid.RowDefinitions><RowDefinition Height='Auto'/><RowDefinition Height='*'/><RowDefinition Height='Auto'/><RowDefinition Height='Auto'/></Grid.RowDefinitions>
    <!-- header: the suite's mark (its five levels, in no product's colour), name, version -->
    <Grid x:Name='Header' Background='Transparent' Margin='28,24,20,4'>
      <Grid.ColumnDefinitions><ColumnDefinition Width='Auto'/><ColumnDefinition Width='*'/><ColumnDefinition Width='Auto'/></Grid.ColumnDefinitions>
      <Border Width='44' Height='44' CornerRadius='11' Background='#1B1E22' BorderBrush='#1FFFFFFF' BorderThickness='1'>
        <Path Data='M3,8.5 V11.5 M6.5,5.5 V14.5 M10,2.5 V17.5 M13.5,6.5 V13.5 M17,9 V11' Stroke='#EDEEF0' StrokeThickness='2' StrokeStartLineCap='Round' StrokeEndLineCap='Round' Width='20' Height='20' HorizontalAlignment='Center' VerticalAlignment='Center'/>
      </Border>
      <StackPanel Grid.Column='1' Margin='16,0,0,0' VerticalAlignment='Center'>
        <TextBlock x:Name='Title' Text='Auto Audio' FontFamily='Segoe UI Variable Display, Segoe UI' FontSize='21' FontWeight='SemiBold' Foreground='{StaticResource Text}'/>
        <TextBlock x:Name='Subtitle' FontSize='12.5' Foreground='{StaticResource Text2}' Margin='0,3,0,0' TextTrimming='CharacterEllipsis'/>
      </StackPanel>
      <Button x:Name='CloseButton' Grid.Column='2' Style='{StaticResource Close}' VerticalAlignment='Top'/>
    </Grid>
    <ScrollViewer Grid.Row='1' VerticalScrollBarVisibility='Auto' HorizontalScrollBarVisibility='Disabled' Focusable='False' Margin='0,10,0,0'>
      <StackPanel x:Name='Rows' Margin='28,0,28,0'/>
    </ScrollViewer>
    <!-- where the plugins go: a well, like everything in the suite that states a fact -->
    <Border Grid.Row='2' Margin='28,18,28,0' CornerRadius='8' Background='{StaticResource Well}' BorderBrush='{StaticResource Line2}' BorderThickness='1' Padding='14,10,10,10'>
      <Grid>
        <Grid.ColumnDefinitions><ColumnDefinition Width='*'/><ColumnDefinition Width='Auto'/></Grid.ColumnDefinitions>
        <StackPanel VerticalAlignment='Center'>
          <TextBlock x:Name='FolderLabel' Text='Installs to' FontSize='11.5' Foreground='{StaticResource Text3}'/>
          <TextBlock x:Name='Folder' Margin='0,3,0,0' FontSize='13' Foreground='{StaticResource Text}' TextTrimming='CharacterEllipsis'/>
        </StackPanel>
        <Button x:Name='Change' Grid.Column='1' Style='{StaticResource Quiet}' Height='32' FontSize='12.5' Content='Change…' Margin='12,0,0,0' VerticalAlignment='Center'/>
      </Grid>
    </Border>
    <Grid Grid.Row='3' Margin='28,20,28,26'>
      <Grid.ColumnDefinitions><ColumnDefinition Width='*'/><ColumnDefinition Width='Auto'/><ColumnDefinition Width='Auto'/></Grid.ColumnDefinitions>
      <TextBlock x:Name='Status' FontSize='12.5' Foreground='{StaticResource Text2}' TextWrapping='Wrap' VerticalAlignment='Center' Margin='0,0,18,0' LineHeight='18'/>
      <Button x:Name='Second' Grid.Column='1' Style='{StaticResource Quiet}' Margin='0,0,10,0' Visibility='Collapsed'/>
      <Button x:Name='Go' Grid.Column='2' Style='{StaticResource Primary}' IsDefault='True'/>
    </Grid>
  </Grid>
</Border>";
    // One plugin: its mark, what it is, its state, its switch; under it the line that fills while it goes in.
    const string RowXaml = @"
<Grid xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
  <Grid.RowDefinitions><RowDefinition Height='Auto'/><RowDefinition Height='2'/></Grid.RowDefinitions>
  <Grid Margin='0,14,0,14'>
    <Grid.ColumnDefinitions><ColumnDefinition Width='Auto'/><ColumnDefinition Width='*'/><ColumnDefinition Width='Auto'/><ColumnDefinition Width='Auto'/></Grid.ColumnDefinitions>
    <Border x:Name='Tile' Width='40' Height='40' CornerRadius='10' BorderThickness='1' VerticalAlignment='Center'>
      <Grid Width='20' Height='20'>
        <Path x:Name='Mark' StrokeThickness='2' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round'/>
        <Path x:Name='Dots'/>
      </Grid>
    </Border>
    <StackPanel Grid.Column='1' Margin='16,0,16,0' VerticalAlignment='Center'>
      <TextBlock x:Name='Name' FontSize='15' FontWeight='SemiBold' Foreground='#EDEEF0'/>
      <TextBlock x:Name='Line' FontSize='12.5' Foreground='#A8ACB3' Margin='0,3,0,0' TextWrapping='Wrap' LineHeight='17'/>
    </StackPanel>
    <StackPanel Grid.Column='2' Orientation='Horizontal' VerticalAlignment='Center' Margin='0,0,16,0'>
      <Path x:Name='Tick' Data='M1,6 L5,10 L13,1' Stroke='#62D0A0' StrokeThickness='2' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round' StrokeDashArray='12 12' StrokeDashOffset='12' Margin='0,0,8,0' VerticalAlignment='Center' Width='14' Height='11' Opacity='0'/>
      <TextBlock x:Name='State' FontSize='12.5' Foreground='#A8ACB3' VerticalAlignment='Center' MinWidth='64' TextAlignment='Right'/>
    </StackPanel>
    <ToggleButton x:Name='Pick' Grid.Column='3' IsChecked='True' VerticalAlignment='Center'/>
  </Grid>
  <Border Grid.Row='1' Background='#12FFFFFF' CornerRadius='1'/>
  <Border x:Name='Fill' Grid.Row='1' CornerRadius='1' RenderTransformOrigin='0,0.5'><Border.RenderTransform><ScaleTransform x:Name='FillScale' ScaleX='0'/></Border.RenderTransform></Border>
</Grid>";

    sealed class Row { public Plugin Plugin; public ToggleButton Pick; public TextBlock Name, Line, State; public System.Windows.Shapes.Path Tick; public Border Fill, Tile; public ScaleTransform Scale; public Brush Accent; public bool Done, Error; }
    readonly List<Row> rows = new List<Row>();
    readonly Border root;
    readonly TextBlock subtitle, folderText, folderLabel, status;
    readonly Button go, second, change, close;
    readonly bool removing;
    string folder;
    bool working, finished;
    public bool Failed;
    public bool Register = true; // --no-register: put the plugins in place and leave Installed apps alone

    T Find<T>(string name) where T : class { return root.FindName(name) as T; }
    Brush Res(string key) { return (Brush)root.FindResource(key); }

    public Shell(string destination, string pick, bool uninstall, bool startNow, string shot, string state)
    {
        folder = destination;
        removing = uninstall;
        Title = "Auto Audio";
        // One fixed composition that also fits a small or heavily scaled screen: the window is never
        // wider or taller than the work area, the plugin lines wrap, and the rows scroll if they must.
        var area = SystemParameters.WorkArea;
        Width = Math.Min(760, Math.Max(520, area.Width - 24)); MaxHeight = Math.Max(420, area.Height - 24); SizeToContent = SizeToContent.Height;
        WindowStyle = WindowStyle.None; AllowsTransparency = true; Background = Brushes.Transparent; ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        FontFamily = new FontFamily("Segoe UI Variable Text, Segoe UI");
        UseLayoutRounding = true;
        TextOptions.SetTextFormattingMode(this, TextFormattingMode.Ideal);
        root = (Border)XamlReader.Parse(Xaml);
        Content = root;
        subtitle = Find<TextBlock>("Subtitle"); folderText = Find<TextBlock>("Folder"); folderLabel = Find<TextBlock>("FolderLabel"); status = Find<TextBlock>("Status");
        go = Find<Button>("Go"); second = Find<Button>("Second"); change = Find<Button>("Change"); close = Find<Button>("CloseButton");
        System.Windows.Automation.AutomationProperties.SetName(close, "Close");
        var list = Find<StackPanel>("Rows");
        for (int i = 0; i < Suite.Plugins.Length; i++)
        {
            var p = Suite.Plugins[i];
            var grid = (Grid)XamlReader.Parse(RowXaml);
            var row = new Row { Plugin = p, Pick = (ToggleButton)grid.FindName("Pick"), Name = (TextBlock)grid.FindName("Name"), Line = (TextBlock)grid.FindName("Line"), State = (TextBlock)grid.FindName("State"), Tick = (System.Windows.Shapes.Path)grid.FindName("Tick"), Fill = (Border)grid.FindName("Fill"), Tile = (Border)grid.FindName("Tile"), Accent = Theme.Tint(p.Accent, 1) };
            row.Scale = (ScaleTransform)row.Fill.RenderTransform;
            row.Tile.Background = Theme.Tint(p.Accent, .12); row.Tile.BorderBrush = Theme.Tint(p.Accent, .3);
            var mark = (System.Windows.Shapes.Path)grid.FindName("Mark"); mark.Data = Geometry.Parse(p.Mark); mark.Stroke = row.Accent;
            if (p.Dots != null) { var dots = (System.Windows.Shapes.Path)grid.FindName("Dots"); dots.Data = Geometry.Parse(p.Dots); dots.Fill = row.Accent; }
            row.Fill.Background = row.Accent;
            row.Pick.Style = (Style)root.FindResource("Switch");
            row.Pick.Foreground = row.Accent;
            row.Pick.IsChecked = !(i < pick.Length && pick[i] == '0');
            System.Windows.Automation.AutomationProperties.SetName(row.Pick, p.Name);
            row.Name.Text = p.Name; row.Line.Text = p.Line;
            row.Pick.Checked += (s, e) => Refresh(); row.Pick.Unchecked += (s, e) => Refresh();
            rows.Add(row); list.Children.Add(grid);
        }
        Find<Grid>("Header").MouseLeftButtonDown += (s, e) => { if (e.ButtonState == MouseButtonState.Pressed) try { DragMove(); } catch { } };
        close.Click += (s, e) => Close();
        change.Click += (s, e) => ChooseFolder();
        go.Click += (s, e) => { if (finished) Close(); else Start(); };
        second.Click += (s, e) => { try { Process.Start("explorer.exe", "\"" + folder + "\""); } catch { } };
        KeyDown += (s, e) => { if (e.Key == Key.Escape && !working) Close(); };
        Closing += (s, e) => { if (working) e.Cancel = true; };
        Refresh();
        if (shot != null) Loaded += (s, e) => Dispatcher.BeginInvoke(new Action(() => Picture(shot, state)), System.Windows.Threading.DispatcherPriority.ApplicationIdle);
        else
        {
            // The window arrives once, quietly; nothing else on it moves until the user acts.
            root.Opacity = 0;
            Loaded += (s, e) =>
            {
                root.BeginAnimation(OpacityProperty, new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(180)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
                if (startNow) Start();
            };
        }
    }

    static string Megabytes(long bytes) { return (bytes / 1048576.0).ToString("0.0") + " MB"; }
    string Chosen() { return new string(rows.Select(r => r.Pick.IsChecked == true ? '1' : '0').ToArray()); }
    void Say(string words, string brush) { status.Text = words; status.Foreground = Res(brush); }

    void Refresh()
    {
        if (working || finished) return;
        subtitle.Text = removing ? "Remove the plugins from this computer" : "Version " + Suite.Version + "  ·  three VST3 plugins for Windows, 64-bit";
        folderLabel.Text = removing ? "Removes from" : "Installs to";
        folderText.Text = folder; folderText.ToolTip = folder;
        change.Visibility = removing ? Visibility.Collapsed : Visibility.Visible;
        bool valid = Suite.ValidFolder(folder);
        foreach (var r in rows)
        {
            bool there = valid && Suite.Present(r.Plugin, folder), legacy = valid && Suite.LegacyPresent(r.Plugin, folder);
            r.State.Foreground = Res("Text2");
            r.State.Text = removing ? (there || legacy ? "Installed" : "Not installed") : there ? "Replaces installed" : legacy ? "Replaces Note Bend" : Megabytes(r.Plugin.Bytes);
            if (removing && !there && !legacy) { r.Pick.IsChecked = false; r.Pick.IsEnabled = false; }
            r.Name.Opacity = r.Line.Opacity = r.Tile.Opacity = r.Pick.IsChecked == true ? 1 : .45;
        }
        int n = rows.Count(r => r.Pick.IsChecked == true);
        go.Content = (removing ? "Remove " : "Install ") + n + (n == 1 ? " plugin" : " plugins");
        go.IsEnabled = n > 0 && valid;
        if (!valid) Say("This folder cannot be used. Choose a folder on a drive of this computer.", "Warn");
        else if (n == 0) Say(removing ? "Nothing of Auto Audio is installed in this folder." : "Switch on at least one plugin.", "Text2");
        else if (removing) Say("Your projects and their settings are not touched.", "Text2");
        else Say("Close your DAW first if it is running." + (Suite.NeedsPermission(folder) ? " Windows will ask for permission to write to this folder." : ""), "Text2");
    }

    void ChooseFolder()
    {
        using (var dialog = new System.Windows.Forms.FolderBrowserDialog { Description = "Folder for VST3 plugins. Your DAW must be set to scan it.", SelectedPath = folder, ShowNewFolderButton = true })
            if (dialog.ShowDialog() == System.Windows.Forms.DialogResult.OK) { folder = dialog.SelectedPath; Refresh(); }
    }

    void Animate(Row r, double to, int ms)
    {
        r.Scale.BeginAnimation(ScaleTransform.ScaleXProperty, new DoubleAnimation(to, TimeSpan.FromMilliseconds(ms)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
    }
    void MarkDone(Row r, string words)
    {
        r.Done = true;
        Animate(r, 1, 220);
        r.Fill.Background = Res("Ok");
        r.State.Text = words; r.State.Foreground = Res("Ok");
        r.Tick.Opacity = 1;
        r.Tick.BeginAnimation(Shape.StrokeDashOffsetProperty, new DoubleAnimation(12, 0, TimeSpan.FromMilliseconds(320)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
    }
    void MarkError(Row r, string words)
    {
        r.Error = true;
        r.Fill.Background = Res("Bad");
        Animate(r, 1, 160);
        r.State.Text = "Not done"; r.State.Foreground = Res("Bad");
        Say(r.Plugin.Name + ": " + words, "Text");
    }

    async void Start()
    {
        if (working) return;
        if (!Suite.ValidFolder(folder)) { Refresh(); return; }
        // The VST3 folder belongs to Windows: when this copy may not write there it starts again
        // with permission, in the same place on the screen, and goes straight on.
        if (!Suite.CanWrite(folder))
        {
            try
            {
                var self = Process.GetCurrentProcess().MainModule.FileName;
                Process.Start(new ProcessStartInfo(self, (removing ? "--uninstall " : "") + (Register ? "" : "--no-register ") + "--go --dest \"" + folder + "\" --pick " + Chosen() + " --at " + Left.ToString("0") + "," + Top.ToString("0")) { UseShellExecute = true, Verb = "runas" });
                Close();
            }
            catch (Win32Exception)
            {
                Say("Windows needs your permission for that folder. Press the button again and allow it, or choose another folder.", "Warn");
            }
            return;
        }
        working = true;
        go.IsEnabled = false; change.IsEnabled = false; close.IsEnabled = false;
        foreach (var r in rows) { r.Pick.IsEnabled = false; r.Error = false; }
        var queue = rows.Where(x => x.Pick.IsChecked == true && !x.Done).ToList();
        int step = 0;
        foreach (var r in queue)
        {
            step++;
            r.Fill.Background = r.Accent;
            r.State.Foreground = Res("Text");
            r.State.Text = removing ? "Removing" : "Installing";
            Say((removing ? "Removing " : "Installing ") + r.Plugin.Name + (queue.Count > 1 ? "  ·  " + step + " of " + queue.Count : ""), "Text2");
            var row = r; var target = folder; var started = DateTime.UtcNow;
            try
            {
                await Task.Run(() =>
                {
                    if (removing) Suite.Remove(row.Plugin, target);
                    else Suite.Install(row.Plugin, target, f => Dispatcher.BeginInvoke(new Action(() => { if (!row.Done) Animate(row, f * .96, 120); })));
                });
                // A plugin is a few megabytes and lands in a blink; each row is given the time to be seen.
                var left = 420 - (int)(DateTime.UtcNow - started).TotalMilliseconds;
                if (left > 0) { Animate(row, .96, left); await Task.Delay(left); }
                MarkDone(row, removing ? "Removed" : "Installed");
                await Task.Delay(160);
            }
            catch (Exception e) { MarkError(row, Suite.Explain(e)); }
        }
        working = false;
        close.IsEnabled = true;
        bool anyError = rows.Any(r => r.Error);
        Failed = anyError;
        if (anyError)
        {
            go.IsEnabled = true; go.Content = "Try again";
            return;
        }
        if (Register) { if (removing) Suite.Unregister(); else Suite.Register(folder); }
        finished = true;
        go.IsEnabled = true; go.Content = "Close";
        folderLabel.Text = removing ? "Removed from" : "Installed to";
        Say(removing ? "Auto Audio has been removed." : "Done. Open your DAW and rescan plugins.", "Text");
        change.Visibility = Visibility.Collapsed;
        if (!removing) { second.Content = "Show the folder"; second.Visibility = Visibility.Visible; }
        go.Focus();
    }

    // For the build's own check: the window in a given state, drawn into a PNG without touching the screen.
    void Picture(string file, string state)
    {
        if (state == "working") { working = true; go.IsEnabled = false; change.IsEnabled = false; MarkStatic(rows[0], 1, true); rows[1].Scale.ScaleX = .55; rows[1].State.Text = "Installing"; rows[1].State.Foreground = Res("Text"); Say("Installing Auto Master  ·  2 of 3", "Text2"); foreach (var r in rows) r.Pick.IsEnabled = false; }
        if (state == "done" || state == "remove") { foreach (var r in rows) { MarkStatic(r, 1, true); r.Pick.IsEnabled = false; } finished = true; go.Content = "Close"; change.Visibility = Visibility.Collapsed; folderLabel.Text = "Installed to"; Say("Done. Open your DAW and rescan plugins.", "Text"); second.Content = "Show the folder"; second.Visibility = Visibility.Visible; }
        if (state == "error") { MarkStatic(rows[0], 1, true); MarkStatic(rows[2], 1, true); foreach (var r in rows) r.Pick.IsEnabled = false; MarkError(rows[1], "In use or protected. Close your DAW and try again."); rows[1].Scale.BeginAnimation(ScaleTransform.ScaleXProperty, null); rows[1].Scale.ScaleX = 1; go.Content = "Try again"; }
        UpdateLayout();
        Dispatcher.BeginInvoke(new Action(() =>
        {
            var dpi = 144.0; // one and a half times the layout size, so small text can be judged
            var bitmap = new RenderTargetBitmap((int)(ActualWidth * dpi / 96), (int)(ActualHeight * dpi / 96), dpi, dpi, PixelFormats.Pbgra32);
            var back = new DrawingVisual();
            using (var c = back.RenderOpen()) c.DrawRectangle(new SolidColorBrush(Color.FromRgb(0x2B, 0x2E, 0x33)), null, new Rect(0, 0, ActualWidth, ActualHeight));
            bitmap.Render(back); bitmap.Render(root);
            var png = new PngBitmapEncoder(); png.Frames.Add(BitmapFrame.Create(bitmap));
            using (var s = File.Create(file)) png.Save(s);
            working = false; Close();
        }), System.Windows.Threading.DispatcherPriority.ApplicationIdle);
    }
    void MarkStatic(Row r, double fill, bool done)
    {
        r.Scale.ScaleX = fill;
        if (!done) return;
        r.Done = true; r.Fill.Background = Res("Ok"); r.State.Text = "Installed"; r.State.Foreground = Res("Ok"); r.Tick.Opacity = 1; r.Tick.StrokeDashOffset = 0;
    }
}
