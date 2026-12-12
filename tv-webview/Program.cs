// API 8 / Tizen 6 uses Window.Instance.
#pragma warning disable CS0618
using System;
using System.IO;
using Path = System.IO.Path;
using System.Reflection;
using System.Runtime.InteropServices;
using Tizen.NUI;
using Tizen.NUI.BaseComponents;

namespace NvWebPilot
{
    // Keep startup independent of the web engine assembly and type loader.
    static class Boot
    {
        [DllImport("libcapi-appfw-application.so.0")] static extern IntPtr app_get_data_path();
        [DllImport("libc", EntryPoint="free")] static extern void Free(IntPtr p);
        static string path;
        public static string Previous { get; private set; }
        public static string Current { get; private set; }

        public static void Attach(string directory)
        {
            if (path != null || String.IsNullOrEmpty(directory)) return;
            try
            {
                path = Path.Combine(directory, "pilot-startup-v2.txt");
                string saved = File.Exists(path) ? File.ReadAllText(path).Trim() : "";
                if (saved.Length == 2 && "NWPF".IndexOf(saved[0]) >= 0 && Char.IsDigit(saved[1]))
                    Previous = saved;
            }
            catch { path = null; }
        }

        public static void Mark(string step)
        {
            Current = step;
            try { if (path != null) File.WriteAllText(path, step); }
            catch { /* The current launch can still display its stage. */ }
        }

        public static void Main(string[] args)
        {
            try
            {
                var p = app_get_data_path();
                if (p != IntPtr.Zero)
                {
                    try { Attach(Marshal.PtrToStringAnsi(p)); }
                    finally { Free(p); }
                }
            }
            catch { /* DirectoryInfo becomes available after NUI starts. */ }
            Mark("N1");
            new Program().Run(args);
        }
    }

    sealed class Program : NUIApplication
    {
        Window window;
        TextLabel label;
        View browser;
        Timer delay, deadline, settle;
        string entry;
        bool started, requested, failed, loaded, paused, closing, recovery;
        public Program() : base("", WindowMode.Opaque) {}

        protected override void OnCreate()
        {
            base.OnCreate();
            Boot.Attach(DirectoryInfo.Data);
            Boot.Mark("N2");
            window = Window.Instance;
            window.BackgroundColor = Color.Black;
            window.KeyEvent += OnKey;
            label = new TextLabel {
                Position2D = new Position2D(96, 80), Size2D = new Size2D(1650, 800),
                TextColor = Color.White, MultiLine = true, PointSize = 24
            };
            window.Add(label);
            entry = Path.Combine(DirectoryInfo.Resource, "official", "index.html");
            recovery = !String.IsNullOrEmpty(Boot.Previous);
            if (recovery)
            {
                // Never restart a crashing browser automatically.
                Boot.Mark(Boot.Previous);
                Notice("Previous launch stopped at " + Boot.Previous +
                       ".\n\nOK to retry     Back to exit");
                return;
            }
            Notice("N2    TV window ready\n\nOpening Nuvio...");
            // Return control to the TV before creating any web content.
            delay = After(1400, Start);
        }

        void Notice(string message)
        {
            label.Text = "Nuvio Web Pilot    /    2\n\n" + message;
            label.Show();
            label.RaiseToTop();
        }

        Timer After(uint ms, Action callback)
        {
            var timer = new Timer(ms);
            timer.Tick += (sender, args) => {
                if (closing || failed) return false;
                if (paused) return true;
                try { callback(); } catch (Exception ex) { Fail(ex.GetBaseException().GetType().Name); }
                return false;
            };
            timer.Start();
            return timer;
        }

        static MethodInfo Find(View view, string method, params Type[] types)
        {
            return view.GetType().GetMethod(method, types) ?? throw new MissingMethodException(method);
        }

        void Watch(Type type, string name, string handler)
        {
            var evt = type.GetEvent(name) ?? throw new MissingMemberException(name);
            var method = typeof(Program).GetMethod(handler, BindingFlags.Instance | BindingFlags.NonPublic);
            evt.AddEventHandler(browser, Delegate.CreateDelegate(evt.EventHandlerType, this, method));
        }

        void Start()
        {
            if (started || closing) return;
            started = true;
            Boot.Mark("F1");
            if (!File.Exists(entry)) { Fail("Missing index.html"); return; }
            Boot.Mark("W1");
            // The two TV SDKs expose the control under different namespaces.
            // Resolve it only after a usable native window is visible.
            var assembly = typeof(View).Assembly;
            var type = assembly.GetType("Tizen.NUI.WebView") ??
                       assembly.GetType("Tizen.NUI.BaseComponents.WebView");
            if (type == null || !typeof(View).IsAssignableFrom(type))
            {
                Fail("This TV has no compatible NUI WebView");
                return;
            }
            Notice("W2    Opening the TV web engine...");
            delay = After(450, () => CreateView(type));
        }

        void CreateView(Type type)
        {
            Boot.Mark("W2");
            browser = (View)Activator.CreateInstance(type);
            Boot.Mark("W3");
            browser.Size2D = window.WindowSize;
            browser.Focusable = true;
            window.Add(browser);
            Watch(type, "PageLoadFinished", nameof(Finished));
            Watch(type, "PageLoadError", nameof(LoadFailed));
            browser.Show();
            Notice("P1    Opening the official Nuvio page...");
            Boot.Mark("P1");
            deadline = After(30000, () => { if (!loaded) Fail("No page completion after 30 seconds"); });
            requested = true;
            Find(browser, "LoadUrl", typeof(string)).Invoke(browser, new object[] {new Uri(entry).AbsoluteUri});
        }

        void Finished(object sender, EventArgs args)
        {
            if (closing || failed || loaded || !requested) return;
            try
            {
                var url = args?.GetType().GetProperty("PageUrl")?.GetValue(args) as string;
                if (url == "about:blank") return;
                loaded = true;
                Boot.Mark("P2");
                label.Hide();
                FocusManager.Instance.SetCurrentFocusView(browser);
                // A page event doesn't prove that the web app has painted.
                // Keep the checkpoint through the early startup period.
                settle = After(15000, () => Boot.Mark("ready"));
            }
            catch (Exception ex) { Fail(ex.GetBaseException().GetType().Name); }
        }

        void LoadFailed(object sender, EventArgs args)
        {
            if (closing || failed || loaded || !requested) return;
            try
            {
                var error = args?.GetType().GetProperty("ErrorCode")?.GetValue(args);
                Fail("Web page load failed " + error);
            }
            catch { Fail("Web page load failed"); }
        }

        void Fail(string reason)
        {
            failed = true;
            try { browser?.Hide(); } catch {}
            Notice("Stopped at " + Boot.Current + "    " + reason + "\n\nPress Back to exit.");
        }

        void OnKey(object sender, Window.KeyEventArgs args)
        {
            if (closing || args.Key.State != Key.StateType.Down) return;
            string key = args.Key.KeyPressedName;
            if (recovery && (key == "Return" || key == "KP_Enter" || key == "Enter" || key == "Select"))
            {
                recovery = false;
                try { Start(); } catch (Exception ex) { Fail(ex.GetBaseException().GetType().Name); }
                return;
            }
            if (key != "XF86Back" && key != "Escape" && key != "Back") return;
            if (loaded && !failed)
            {
                try
                {
                    if (Find(browser, "CanGoBack").Invoke(browser, null) is bool can && can)
                    {
                        Find(browser, "GoBack").Invoke(browser, null);
                        return;
                    }
                }
                catch { /* Allow Back to close even if navigation isn't supported. */ }
            }
            closing = true;
            Boot.Mark("closed");
            Exit();
        }

        protected override void OnPause()
        {
            paused = true;
            if (!failed && !recovery && loaded) Boot.Mark("paused");
            base.OnPause();
        }

        protected override void OnResume()
        {
            base.OnResume();
            paused = false;
            if (loaded && !failed) { try { FocusManager.Instance.SetCurrentFocusView(browser); } catch {} }
        }

        protected override void OnTerminate()
        {
            closing = true;
            if (loaded && !failed) Boot.Mark("closed");
            base.OnTerminate();
        }
    }
}
