// Host lifecycle only. This has no Tizen runtime or real WebView.
using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using NvWebPilot;
using Tizen.NUI;
using Tizen.NUI.BaseComponents;

class Simulation
{
    public static string Root = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString());
    public static string Mode;
    static void Check(bool ok, string step) { if (!ok) throw new Exception(Mode+" "+step+" "+Boot.Current); }
    public static void Main(string[] args)
    {
        Mode = args[0];
        Directory.CreateDirectory(Path.Combine(Root,"official"));
        string page = Path.Combine(Root,"official","index.html");
        if (Mode!="missing") File.WriteAllText(page,"<html></html>");
        var log = Path.Combine(Root, "pilot-startup-v2.txt");
        if (Mode=="retry") File.WriteAllText(log,"W2");
        var app=new Program();
        app.Run(args);
        var w=Window.Instance;
        Check(WebView.Count==0 && w.Message.Visible,"native first");
        if (Mode=="retry") {
            Check(w.Message.Text.Contains("W2") && Timer.Pending.Count==0,"no crash loop");
            w.Press("Return");
        } else Timer.Fire(1400);
        if (Mode=="missing"){Check(Boot.Current=="F1" && w.Message.Text.Contains("Missing"),"missing file");return;}
        Check(WebView.Count==0,"still deferred");
        Timer.Fire(450);
        if (Mode=="crash"){Check(File.ReadAllText(log)=="W2" && w.Message.Text.Contains("Stopped at W2"),"engine failure");return;}
        var view=w.Browser;
        Check(Boot.Current=="P1" && view.Url==new Uri(page).AbsoluteUri,"URI");
        if (Mode=="timeout"){Timer.Fire(30000);view.Complete();Check(w.Message.Visible && w.Message.Text.Contains("30 seconds"),"deadline");return;}
        if (Mode=="error"){view.Error();view.Complete();Check(w.Message.Visible && w.Message.Text.Contains("failed"),"error");return;}
        if (Mode=="pause")app.Pause();
        view.Complete();
        if (Mode=="pause")app.Resume();
        Check(!w.Message.Visible && Boot.Current=="P2" && FocusManager.Instance.Focused==view,"page loaded");
        Timer.Fire(15000);
        Timer.Fire(30000);
        Check(File.ReadAllText(log)=="ready","stable");
        w.Press("XF86Back");
        Check(app.Exited && File.ReadAllText(log)=="closed","back");
    }
}

namespace Tizen.NUI
{
    public enum WindowMode {Opaque}
    public class NUIApplication
    {
        protected NUIApplication(string name, WindowMode mode){}
        public (string Data,string Resource) DirectoryInfo => (Simulation.Root, Simulation.Root);
        public bool Exited;
        public void Run(string[] args)=>OnCreate();
        public void Pause()=>OnPause();
        public void Resume()=>OnResume();
        public void Exit(){Exited=true;OnTerminate();}
        protected virtual void OnCreate(){}
        protected virtual void OnResume(){}
        protected virtual void OnPause(){}
        protected virtual void OnTerminate(){}
    }
    public class Color {public static Color White,Black;}
    public class Size2D {public Size2D(int w,int h){}}
    public class Position2D {public Position2D(int x,int y){}}
    public class FocusManager
    {
        public static FocusManager Instance=new FocusManager();
        public View Focused;
        public void SetCurrentFocusView(View v){Focused=v;}
    }
    public class Timer
    {
        public static Dictionary<uint,Timer> Pending=new Dictionary<uint,Timer>();
        readonly uint ms;
        public Timer(uint ms){this.ms=ms;}
        public event Func<object,EventArgs,bool> Tick;
        public void Start(){Pending.Add(ms,this);}
        public static void Fire(uint ms){var t=Pending[ms];if(!t.Tick(t,EventArgs.Empty))Pending.Remove(ms);}
    }
    public class Key
    {
        public enum StateType { Down }
        public StateType State;
        public string KeyPressedName;
    }
    public class Window
    {
        public static Window Instance=new Window();
        public Color BackgroundColor;
        public Size2D WindowSize=new Size2D(1920,1080);
        public class KeyEventArgs:EventArgs {public Key Key;}
        public event EventHandler<KeyEventArgs> KeyEvent;
        public TextLabel Message;
        public WebView Browser;
        public void Add(View v){if(v is TextLabel m)Message=m;if(v is WebView b)Browser=b;}
        public void Press(string k)=>KeyEvent(this,new KeyEventArgs{Key=new Key{KeyPressedName=k}});
    }
    public class WebView : View
    {
        public static int Count;
        public WebView(){Count++;if(Simulation.Mode=="crash") throw new InvalidOperationException();}
        public class Page:EventArgs{ public string PageUrl{get;set;} }
        public event EventHandler<Page> PageLoadFinished,PageLoadError;
        public string Url;
        public void LoadUrl(string url){Url=url;}
        public void Complete()=>PageLoadFinished(this,new Page{PageUrl=Url});
        public void Error()=>PageLoadError(this,new Page());
        public bool CanGoBack()=>false;
    }
}
namespace Tizen.NUI.BaseComponents
{
    public class View
    {
        public Size2D Size2D;
        public Position2D Position2D;
        public bool Focusable,Visible;
        public void Show(){Visible=true;}
        public void Hide(){Visible=false;}
        public void RaiseToTop(){}
    }
    public class TextLabel : View
    {
        public string Text;
        public Color TextColor;
        public int PointSize;
        public bool MultiLine;
    }
}
