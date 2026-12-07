/*
Mario Party N64 Collection: what Windows says about this device's touch, pen, rotation and form (build-055), to find
how the collection can tell a tablet from a desktop. Run it on each device and compare; nothing is changed.

  clang-cl -nologo -O1 tools\tablet_probe.c -Fe:TabletProbe.exe user32.lib powrprof.lib

Signals:
  touch      GetSystemMetrics(SM_DIGITIZER): NID_INTEGRATED_TOUCH (a touch screen built in), NID_INTEGRATED_PEN,
             NID_READY; SM_MAXIMUMTOUCHES (touch points). Control Panel's "Pen and Touch" shows the same.
  pen        GetSystemMetrics(SM_TABLETPC): nonzero when the Tablet PC (pen) services are present.
  slate      GetSystemMetrics(SM_CONVERTIBLESLATEMODE): 0 while a convertible is in its tablet posture (keyboard off or
             folded back), nonzero as a laptop; SM_SYSTEMDOCKED.
  rotation   GetAutoRotationState: no AR_NOSENSOR flag means a rotation sensor (the "Rotation lock" setting).
  role       PowerDeterminePlatformRoleEx(POWER_PLATFORM_ROLE_V2): PlatformRoleSlate (8) is what the maker declared for a
             tablet; 1 desktop, 2 mobile (laptop).
*/
#include <windows.h>
#include <powrprof.h>
#include <stdio.h>

#ifndef SM_CONVERTIBLESLATEMODE
#define SM_CONVERTIBLESLATEMODE 0x2003
#endif
#ifndef SM_SYSTEMDOCKED
#define SM_SYSTEMDOCKED 0x2004
#endif

int main(void) {
    int digitizer = GetSystemMetrics(SM_DIGITIZER);
    AR_STATE rotation = 0;
    BOOL rotation_known = GetAutoRotationState(&rotation);
    POWER_PLATFORM_ROLE role = PowerDeterminePlatformRoleEx(POWER_PLATFORM_ROLE_V2);
    static const char* roles[] = { "unspecified", "desktop", "mobile", "workstation", "enterprise server",
                                   "SOHO server", "appliance PC", "performance server", "slate" };
    int touch = (digitizer & NID_INTEGRATED_TOUCH) != 0;
    int sensor = rotation_known && !(rotation & AR_NOSENSOR);
    int slate_now = GetSystemMetrics(SM_CONVERTIBLESLATEMODE) == 0;

    printf("touch screen built in:  %s (SM_DIGITIZER 0x%X: integrated touch %d, external touch %d, integrated pen %d,"
           " external pen %d, ready %d; %d touch points)\n",
           touch ? "yes" : "no", digitizer, !!(digitizer & NID_INTEGRATED_TOUCH), !!(digitizer & NID_EXTERNAL_TOUCH),
           !!(digitizer & NID_INTEGRATED_PEN), !!(digitizer & NID_EXTERNAL_PEN), !!(digitizer & NID_READY),
           GetSystemMetrics(SM_MAXIMUMTOUCHES));
    printf("pen (Tablet PC):        %s (SM_TABLETPC %d)\n", GetSystemMetrics(SM_TABLETPC) ? "yes" : "no",
           GetSystemMetrics(SM_TABLETPC));
    printf("tablet posture now:     %s (SM_CONVERTIBLESLATEMODE %d, docked %d)\n", slate_now ? "yes" : "no",
           GetSystemMetrics(SM_CONVERTIBLESLATEMODE), GetSystemMetrics(SM_SYSTEMDOCKED));
    printf("rotation sensor:        %s (GetAutoRotationState %s, 0x%X)\n", sensor ? "yes" : "no",
           rotation_known ? "ok" : "failed", (unsigned)rotation);
    printf("platform role:          %s (%d)\n", (unsigned)role < 9 ? roles[role] : "?", (int)role);
    printf("\nlooks like a tablet:    %s\n",
           (role == PlatformRoleSlate || (touch && sensor)) ? "yes" : "no");
    printf("\nPress Enter to close.");
    getchar();
    return 0;
}
