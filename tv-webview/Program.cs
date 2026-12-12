using System;
using System.IO;
using ElmSharp;
using Tizen.Applications;
using Browser = Tizen.WebView.WebView;
using Chromium = Tizen.WebView.Chromium;

namespace NvWebPilot
{
    sealed class Program : CoreUIApplication
    {
        Window window;
        Browser browser;
        Label status;
        bool initialized, loaded;

        protected override void OnCreate()
        {
            base.OnCreate();
            window = new Window("NvWebPilot");
            var background = new Background(window) { Color = Color.Black };
            window.AddResizeObject(background);
            background.Show();
            window.BackButtonPressed += Back;
            window.Show();
            status = new Label(window) { AlignmentX = 0.5, AlignmentY = 0.5, WeightX = 1, WeightY = 1 };
            window.AddResizeObject(status);
            Message("Starting the TV web engine...");
            try { OpenFrontend(); }
            catch (Exception ex) { Message("WebView could not start (" + ex.GetType().Name + "). Press Back to exit."); }
        }

        void Message(string text)
        {
            browser?.Hide();
            status.Text = "<font_size=32><color=#ffffff>" + text + "</color></font_size>";
            status.Show();
        }

        void OpenFrontend()
        {
            string entry = Path.Combine(Application.Current.DirectoryInfo.Resource, "official", "index.html");
            if (!File.Exists(entry)) { Message("Missing web entry point. Press Back to exit."); return; }
            if (Chromium.Initialize() <= 0) { Message("No compatible Chromium engine. Press Back to exit."); return; }
            initialized = true;
            browser = new Browser(window);
            var settings = browser.GetSettings();
            settings.JavaScriptEnabled = true;
            settings.LoadImageAutomatically = true;
            browser.LoadError += (sender, args) => {
                if (!loaded) Message("WebView could not load the local app. Press Back to exit.");
            };
            browser.LoadFinished += (sender, args) => {
                loaded = true;
                status.Hide();
                browser.Show();
                browser.SetFocus(true);
            };
            window.AddResizeObject(browser);
            browser.Show();
            browser.SetFocus(true);
            browser.LoadUrl(new Uri(entry).AbsoluteUri);
        }

        void Back(object sender, EventArgs args)
        {
            if (loaded && browser.CanGoBack()) browser.GoBack();
            else Exit();
        }

        protected override void OnPause()
        {
            if (loaded) browser.Suspend();
            base.OnPause();
        }

        protected override void OnResume()
        {
            base.OnResume();
            if (loaded) { browser.Resume(); browser.SetFocus(true); }
        }

        protected override void OnTerminate()
        {
            if (browser != null) browser.Unrealize();
            if (initialized) Chromium.Shutdown();
            base.OnTerminate();
        }

        static void Main(string[] args)
        {
            Elementary.Initialize();
            Elementary.ThemeOverlay();
            new Program().Run(args);
        }
    }
}
