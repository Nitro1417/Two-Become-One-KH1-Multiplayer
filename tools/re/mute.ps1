# Mutes the given processes in the Windows volume mixer (process ids as arguments); nothing else's sound changes.
Add-Type -TypeDefinition @'
using System;using System.Runtime.InteropServices;
public class BG{
[DllImport("user32")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int t,uint f);
[DllImport("user32")]public static extern bool GetWindowRect(IntPtr h,out R r);
[DllImport("user32")]public static extern IntPtr GetForegroundWindow();
[DllImport("user32")]public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);
public struct R{public int l,t,r,b;}
[ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]class DE{}
[Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IDE{int n1();[PreserveSig]int GetDefaultAudioEndpoint(int f,int r,out IMD d);}
[Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IMD{[PreserveSig]int Activate(ref Guid g,int c,IntPtr p,[MarshalAs(UnmanagedType.IUnknown)]out object o);}
[Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IM2{int a();int b();[PreserveSig]int GetSessionEnumerator(out ISE e);}
[Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface ISE{[PreserveSig]int GetCount(out int n);[PreserveSig]int GetSession(int i,out ISC s);}
[Guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface ISC{int a();int b();int c();int d();int e();int f();int g();int h();int i();int j();int k();[PreserveSig]int GetProcessId(out uint p);}
[Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface ISV{int a();int b();[PreserveSig]int SetMute(bool m,ref Guid g);[PreserveSig]int GetMute(out bool m);}
public static string Mute(uint[] ids){var de=(IDE)(object)new DE();IMD d;de.GetDefaultAudioEndpoint(0,1,out d);var g=new Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F");object o;d.Activate(ref g,23,IntPtr.Zero,out o);ISE e;((IM2)o).GetSessionEnumerator(out e);int n;e.GetCount(out n);string s="";
for(int i=0;i<n;i++){ISC c;e.GetSession(i,out c);uint p;c.GetProcessId(out p);if(Array.IndexOf(ids,p)>=0){var z=Guid.Empty;var v=(ISV)c;v.SetMute(true,ref z);bool m;v.GetMute(out m);s+=p+" muted="+m+"; ";}}return s;}}
'@
Start-Sleep 0
[BG]::Mute([uint32[]]$args)
