// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 LidSleepGuard contributors
#ifndef VERSION
#define VERSION "dev"
#endif
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPM.h>
// LidSleepGuard: per-user, event-driven lid and AC handling.
// No preference changes, network, or privileged helper. Only guards ordinary idle sleep.
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/sysctl.h>
#include <sys/stat.h>
#include <sys/time.h>

enum { UNKNOWN = -1, BATTERY = 0, AC = 1 };
typedef struct {
    int power, lid, disabled, attached, causes;
    bool console;
    long long sleep;
} State;
typedef enum { SKIP, DEFER, REQUEST } Decision;

static long long startSleep;
static CFRunLoopTimerRef pending;
static int checks;
static double armedAt;
static bool dry;

static void note(const char *text) {
    time_t t = time(NULL);
    struct tm fields;
    localtime_r(&t, &fields);
    char buf[32];
    strftime(buf, sizeof buf, "%F %T", &fields);
    fprintf(stderr, "%s  %s\n", buf, text);
}
static int property(io_service_t node, CFStringRef name) {
    if (!node)
        return UNKNOWN;
    CFTypeRef value = IORegistryEntryCreateCFProperty(node, name, kCFAllocatorDefault, 0);
    if (!value)
        return UNKNOWN;
    int result = UNKNOWN;
    if (CFGetTypeID(value) == CFBooleanGetTypeID())
        result = CFBooleanGetValue(value);
    CFRelease(value);
    return result;
}
static int source(void) {
    CFTypeRef blob = IOPSCopyPowerSourcesInfo();
    if (!blob)
        return UNKNOWN;
    CFStringRef type = IOPSGetProvidingPowerSourceType(blob);
    int result = UNKNOWN;
    if (type && CFEqual(type, CFSTR(kIOPMACPowerKey)))
        result = AC;
    if (type && CFEqual(type, CFSTR(kIOPMBatteryPowerKey)))
        result = BATTERY;
    CFRelease(blob);
    return result;
}
static State readstate(void) {
    State s = {.power = source(), .sleep = -1};
    io_service_t root =
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    s.lid = property(root, CFSTR("AppleClamshellState"));
    s.disabled = property(root, CFSTR("SleepDisabled"));
    s.causes = property(root, CFSTR("AppleClamshellCausesSleep"));
    if (root)
        IOObjectRelease(root);
    io_service_t batt =
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSmartBattery"));
    s.attached = property(batt, CFSTR("ExternalConnected"));
    if (batt)
        IOObjectRelease(batt);
    struct stat st;
    s.console = stat("/dev/console", &st) == 0 && st.st_uid == getuid();
    struct timeval tv = {0};
    size_t size = sizeof tv;
    if (sysctlbyname("kern.sleeptime", &tv, &size, NULL, 0) == 0)
        s.sleep = tv.tv_sec * 1000000LL + tv.tv_usec;
    return s;
}
// Unknown or inconsistent readings never result in a sleep request.
static bool eligible(State s) {
    return s.lid == 1 && s.power == BATTERY && s.attached == 0 && s.console && s.sleep >= 0;
}
static bool stayAwake(State s) {
    return s.console && (s.lid == 0 || (s.power == AC && s.attached == 1));
}
static bool target(State s) { return s.lid == 1 && s.power == BATTERY; }
static Decision decide(State s, long long before, int count, double elapsed) {
    if (!eligible(s) || s.sleep != before || elapsed > 32 || elapsed < 0)
        return SKIP;
    if (s.disabled != 0 || s.causes != 1)
        return count < 3 ? DEFER : SKIP;
    return REQUEST;
}
static IOPMAssertionID idle = kIOPMNullAssertionID;
static void protect(State s) {
    if (dry)
        return;
    if (!stayAwake(s)) {
        if (idle != kIOPMNullAssertionID) {
            IOPMAssertionRelease(idle);
            idle = kIOPMNullAssertionID;
        }
    } else if (idle == kIOPMNullAssertionID) {
        if (IOPMAssertionCreateWithName(
                kIOPMAssertionTypePreventUserIdleSystemSleep, kIOPMAssertionLevelOn,
                CFSTR("LidSleepGuard: lid open or AC connected"), &idle) != kIOReturnSuccess) {
            idle = kIOPMNullAssertionID;
            note("Could not acquire an idle sleep assertion.");
        }
    }
}
static void cancelTimer(void) {
    if (!pending)
        return;
    CFRunLoopTimerInvalidate(pending);
    CFRelease(pending);
    pending = NULL;
}
static void schedule(double delay);
static void check(CFRunLoopTimerRef timer, void *unused) {
    (void)unused;
    if (timer != pending)
        return;
    cancelTimer();
    State s = readstate();
    protect(s);
    Decision d =
        decide(s, startSleep, ++checks, clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e9 - armedAt);
    if (d == DEFER) {
        schedule(8);
        return;
    }
    if (d != REQUEST) {
        note("Skipped sleep. Check lid, power, last sleep and system policy.");
        return;
    }
    if (dry) {
        note("Dry run: would request sleep now.");
        return;
    }
    io_connect_t pm = IOPMFindPowerManagement(MACH_PORT_NULL);
    if (!pm) {
        note("Cannot connect to power management.");
        return;
    }
    State last = readstate();
    if (decide(last, startSleep, 3, clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e9 - armedAt) ==
        REQUEST) {
        note("Lid closed on battery. Requesting sleep once.");
        IOReturn result = IOPMSleepSystem(pm);
        if (result == kIOReturnSuccess)
            note("Request accepted. Check the system log for actual sleep.");
        else
            fprintf(stderr, "IOPMSleepSystem error 0x%08x\n", (unsigned)result);
    }
    IOServiceClose(pm);
}
static void schedule(double delay) {
    pending = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + delay, 0, 0, 0, check, NULL);
    if (pending)
        CFRunLoopAddTimer(CFRunLoopGetMain(), pending, kCFRunLoopDefaultMode);
}
static bool initialized, latched;
static long long lastSleep;
static int lastLid = UNKNOWN, lastPower = UNKNOWN;
// Only a confirmed new closure or AC removal starts an episode. A wake, a
// duplicate notification or starting the service cannot start another one.
static void advance(State s) {
    bool entered =
        initialized && ((s.lid == 1 && lastLid == 0) || (lastPower == AC && s.power == BATTERY));
    bool slept = initialized && lastSleep != s.sleep;
    if (lastLid != s.lid || lastPower != s.power || slept) {
        char msg[180];
        snprintf(msg, sizeof msg,
                 "lid_closed=%d on_battery=%d external_power=%d slept_since_check=%d", s.lid,
                 s.power == BATTERY, s.attached, slept);
        note(msg);
    }
    initialized = true;
    lastLid = s.lid;
    lastPower = s.power;
    lastSleep = s.sleep;
    if (s.lid == 0 || (s.power == AC && s.attached == 1))
        latched = false;
    if (!target(s) || !s.console || slept || s.attached == 1)
        cancelTimer();
    protect(s);
    if (!target(s) || !s.console || latched || !entered || slept || s.sleep < 0)
        return;
    latched = true;
    startSleep = s.sleep;
    armedAt = clock_gettime_nsec_np(CLOCK_MONOTONIC) / 1e9;
    checks = 0;
    note("Lid closed on battery. Checking again in 8 seconds.");
    schedule(8);
}
static void changed(void *unused) {
    (void)unused;
    advance(readstate());
}
static void lidChanged(void *unused, io_service_t service, natural_t type, void *arg) {
    (void)unused;
    (void)service;
    if (type != kIOPMMessageClamshellStateChange)
        return;
    if (!((uintptr_t)arg & kClamshellStateBit))
        cancelTimer();
    advance(readstate());
}
static void reconcile(CFRunLoopTimerRef t, void *p) {
    (void)t;
    changed(p);
}
#ifdef NDEBUG
#error "Keep assertions enabled for --test"
#endif
static void tests(void) {
    dry = true;
    State s = {BATTERY, 1, 0, 0, 1, true, 42};
    advance(s);
    assert(!pending); // Starting on battery with the lid closed must be inert.
    assert(decide(s, 42, 1, 8) == REQUEST && !stayAwake(s));
    assert(decide(s, 41, 1, 8) == SKIP && decide(s, 42, 1, 80) == SKIP);
    s.disabled = 1;
    assert(decide(s, 42, 1, 8) == DEFER && decide(s, 42, 3, 24) == SKIP);
    s.disabled = 0;
    s.causes = 0;
    assert(decide(s, 42, 3, 24) == SKIP);
    s.causes = 1;
    s.console = false;
    assert(decide(s, 42, 1, 8) == SKIP);
    s.console = true;
    for (int lid = -1; lid <= 1; lid++)
        for (int ac = -1; ac <= 1; ac++)
            for (int plug = -1; plug <= 1; plug++) {
                State v = s;
                v.lid = lid;
                v.power = ac;
                v.attached = plug;
                assert((decide(v, 42, 1, 8) == REQUEST) == (lid == 1 && ac == 0 && plug == 0));
                if (lid == 0 || (ac == AC && plug == 1))
                    assert(stayAwake(v));
            }
    State plugged = s;
    plugged.attached = 1;
    plugged.power = AC;
    State open = s;
    open.lid = 0;
    advance(plugged);
    assert(!pending);
    advance(s);
    assert(pending);
    advance(open);
    assert(!pending);
    advance(s);
    assert(pending);
    advance(plugged);
    assert(!pending);
    advance(open);
    assert(!pending);
    advance(s);
    assert(pending);
    s.sleep++;
    open.sleep = s.sleep;
    advance(s);
    assert(!pending);
    // Replay dark wakes and user activity without a new lid or power edge.
    advance(s);
    assert(!pending);
    advance(open);
    assert(!pending);
    advance(s);
    assert(pending);
    cancelTimer();
    advance(s);
    assert(!pending);
    puts("State & event tests passed");
}
int main(int argc, char **argv) {
    if (argc != 2 || !strcmp(argv[1], "--help")) {
        puts("Usage: LidSleepGuard --status | --dry-run | --watch | --test | --version");
        return argc == 2 ? 0 : 64;
    }
    if (!strcmp(argv[1], "--version")) {
        puts("LidSleepGuard " VERSION);
        return 0;
    }
    if (!strcmp(argv[1], "--test")) {
        tests();
        return 0;
    }
    if (!strcmp(argv[1], "--status")) {
        State s = readstate();
        printf("AC=%d ExternalConnected=%d LidClosed=%d SleepDisabled=%d ClamshellCausesSleep=%d "
               "Console=%d LastSleep=%lld\n",
               s.power, s.attached, s.lid, s.disabled, s.causes, s.console, s.sleep);
        io_connect_t pm = IOPMFindPowerManagement(MACH_PORT_NULL);
        printf("IOPM connection=%s\n", pm ? "ok" : "error");
        if (pm)
            IOServiceClose(pm);
        return !(pm && s.sleep >= 0 && s.console && s.lid >= 0 && s.attached >= 0 && s.power >= 0 &&
                 s.causes >= 0 && s.disabled >= 0);
    }
    dry = !strcmp(argv[1], "--dry-run");
    if (!dry && strcmp(argv[1], "--watch"))
        return 64;
    State initial = readstate();
    if (initial.lid < 0 || initial.attached < 0 || initial.power < 0 || initial.sleep < 0) {
        note("Cannot read the laptop lid, battery or sleep timestamp. Exiting.");
        return 1;
    }
    CFRunLoopSourceRef events = IOPSNotificationCreateRunLoopSource(changed, NULL);
    if (!events)
        return 1;
    CFRunLoopAddSource(CFRunLoopGetMain(), events, kCFRunLoopDefaultMode);
    io_service_t root =
        IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"));
    IONotificationPortRef port = IONotificationPortCreate(kIOMainPortDefault);
    io_object_t notification = 0;
    if (!root || !port ||
        IOServiceAddInterestNotification(port, root, kIOGeneralInterest, lidChanged, NULL,
                                         &notification) != KERN_SUCCESS) {
        note("Lid notifications are unavailable.");
        return 1;
    }
    CFRunLoopAddSource(CFRunLoopGetMain(), IONotificationPortGetRunLoopSource(port),
                       kCFRunLoopDefaultMode);
    // Recover from missed notifications or user switching. Does not wake a sleeping Mac.
    CFRunLoopTimerRef recheck =
        CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 30, 30, 0, 0, reconcile, NULL);
    CFRunLoopAddTimer(CFRunLoopGetMain(), recheck, kCFRunLoopDefaultMode);
    note(dry ? "Dry run. No idle assertions or sleep requests." : "Watching lid and power events.");
    changed(NULL);
    CFRunLoopRun();
    cancelTimer();
    if (idle != kIOPMNullAssertionID)
        IOPMAssertionRelease(idle);
    CFRelease(recheck);
    IOObjectRelease(notification);
    IONotificationPortDestroy(port);
    IOObjectRelease(root);
    CFRelease(events);
    return 0;
}
