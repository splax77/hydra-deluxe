# Sets the CI machine's desktop to 1920 x 1080 and reads the mode back.
#
# The GUI test runner draws at the size of a maximized window on the screen it
# runs on (docs/agents/ui-testing.md), and a GitHub Windows runner's desktop
# starts at 1024 x 768, too narrow for the library and the song panel side by
# side. The change lasts for the session. The step fails loudly when the
# machine does not take the mode.
param([int]$Width = 1920, [int]$Height = 1080)

$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class ScreenMode {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct DEVMODE {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
        public short dmSpecVersion;
        public short dmDriverVersion;
        public short dmSize;
        public short dmDriverExtra;
        public int dmFields;
        public int dmPositionX;
        public int dmPositionY;
        public int dmDisplayOrientation;
        public int dmDisplayFixedOutput;
        public short dmColor;
        public short dmDuplex;
        public short dmYResolution;
        public short dmTTOption;
        public short dmCollate;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
        public short dmLogPixels;
        public int dmBitsPerPel;
        public int dmPelsWidth;
        public int dmPelsHeight;
        public int dmDisplayFlags;
        public int dmDisplayFrequency;
        public int dmICMMethod;
        public int dmICMIntent;
        public int dmMediaType;
        public int dmDitherType;
        public int dmReserved1;
        public int dmReserved2;
        public int dmPanningWidth;
        public int dmPanningHeight;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool EnumDisplaySettingsW(string device, int mode, ref DEVMODE dm);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int ChangeDisplaySettingsW(ref DEVMODE dm, int flags);

    public const int ENUM_CURRENT_SETTINGS = -1;
    public const int DM_PELSWIDTH = 0x80000;
    public const int DM_PELSHEIGHT = 0x100000;

    public static DEVMODE Current() {
        DEVMODE dm = new DEVMODE();
        dm.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
        if (!EnumDisplaySettingsW(null, ENUM_CURRENT_SETTINGS, ref dm))
            throw new Exception("EnumDisplaySettings found no current mode");
        return dm;
    }

    public static int Set(int width, int height) {
        DEVMODE dm = Current();
        dm.dmPelsWidth = width;
        dm.dmPelsHeight = height;
        dm.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
        return ChangeDisplaySettingsW(ref dm, 0);
    }
}
'@

$before = [ScreenMode]::Current()
Write-Host "screen before: $($before.dmPelsWidth) x $($before.dmPelsHeight)"
$result = [ScreenMode]::Set($Width, $Height)
$after = [ScreenMode]::Current()
Write-Host "ChangeDisplaySettings returned $result; screen after: $($after.dmPelsWidth) x $($after.dmPelsHeight)"
if ($after.dmPelsWidth -ne $Width -or $after.dmPelsHeight -ne $Height) {
    throw "ci_set_screen: the screen is $($after.dmPelsWidth) x $($after.dmPelsHeight), not $Width x $Height"
}
