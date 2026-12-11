using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

internal static class PortableStarter
{
    private const string ResourcePrefix = "RoNFixes/";

    [STAThread]
    private static int Main(string[] args)
    {
        bool checkOnly = args.Length > 0 && args[0] == "--check-only";
        try
        {
            string options = CheckOptions(args, checkOnly);
            string local = Environment.GetEnvironmentVariable("LOCALAPPDATA");
            if (string.IsNullOrEmpty(local))
                local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            string release = Assembly.GetExecutingAssembly().GetName().Version.ToString(3);
            string directory = Path.Combine(local, "RoNFixes", "Multiplayer", release);

            // Hold the lock through game exit so that two clicks cannot start two copies.
            using (var mutex = new Mutex(false, @"Local\RoNFixes.Multiplayer.Portable"))
            {
                bool acquired;
                try { acquired = mutex.WaitOne(0); }
                catch (AbandonedMutexException) { acquired = true; }
                if (!acquired)
                    throw new InvalidOperationException("RoNFixes läuft bereits in dieser Windows-Sitzung.");
                try
                {
                    ExtractResources(directory);
                    return StartGame(directory, options, checkOnly);
                }
                finally { mutex.ReleaseMutex(); }
            }
        }
        catch (Exception error)
        {
            if (checkOnly)
                Console.Error.WriteLine(error.Message);
            else
                MessageBox.Show(error.Message, "RoNFixes", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
    }

    private static string CheckOptions(string[] args, bool checkOnly)
    {
        string options = checkOnly ? " -CheckOnly" : string.Empty;
        int first = checkOnly ? 1 : 0;
        if (args.Length == first)
            return options;
        if (args.Length == first + 2 && args[first] == "--game")
        {
            var game = new FileInfo(args[first + 1]);
            if (!game.Exists)
                throw new FileNotFoundException("Die angegebene Spiel-EXE fehlt.", game.FullName);
            return options + " -Game \"" + game.FullName + "\"";
        }
        throw new ArgumentException("Für die Diagnose sind --check-only und --game PFAD verfügbar.");
    }

    private static void ExtractResources(string directory)
    {
        Assembly executable = Assembly.GetExecutingAssembly();
        foreach (string resource in executable.GetManifestResourceNames())
        {
            if (!resource.StartsWith(ResourcePrefix, StringComparison.Ordinal))
                continue;
            string path = Path.Combine(directory, resource.Substring(ResourcePrefix.Length));
            using (Stream source = executable.GetManifestResourceStream(resource))
            using (var buffer = new MemoryStream())
            {
                source.CopyTo(buffer);
                byte[] contents = buffer.ToArray();
                if (File.Exists(path) && File.ReadAllBytes(path).SequenceEqual(contents))
                    continue;

                Directory.CreateDirectory(Path.GetDirectoryName(path));
                string temporary = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
                try
                {
                    File.WriteAllBytes(temporary, contents);
                    if (File.Exists(path))
                        File.Replace(temporary, path, null);
                    else
                        File.Move(temporary, path);
                }
                finally { File.Delete(temporary); }
            }
        }
    }

    private static int StartGame(string directory, string options, bool checkOnly)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = Path.Combine(Environment.SystemDirectory, @"WindowsPowerShell\v1.0\powershell.exe"),
            Arguments = "-NoProfile -ExecutionPolicy Bypass -File \"" +
                Path.Combine(directory, "Start-RoNFixesRelease.ps1") + "\"" + options,
            WorkingDirectory = directory,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardError = true
        };
        using (Process powershell = Process.Start(startInfo))
        {
            string error = powershell.StandardError.ReadToEnd().Trim();
            powershell.WaitForExit();
            if (powershell.ExitCode != 0 && !checkOnly)
            {
                string message = error.Length > 0 ? error : "Rise of Nations konnte nicht gestartet werden.";
                MessageBox.Show(message + "\n\nProtokollordner\n" + Path.Combine(directory, "logs"),
                    "RoNFixes", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
            if (powershell.ExitCode != 0 && checkOnly)
                Console.Error.WriteLine(error);
            return powershell.ExitCode;
        }
    }
}
