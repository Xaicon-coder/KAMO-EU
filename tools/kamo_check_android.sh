#!/usr/bin/env bash
# Starts a debug APK of KAMO on an x86_64 Android emulator and checks what needs no ROM: the menu
# opens and gets GitHub's answer about the latest release, and the performance test's program loads
# the game's library and reaches the game. Made for GitHub's machines (.github/workflows/checks.yml);
# it creates and deletes its own virtual device and needs the Android SDK in ANDROID_HOME.
set -euo pipefail

apk=${1:?usage: tools/kamo_check_android.sh <debug APK>}
app=com.xaicon.kamoeu
image="system-images;android-34;google_apis;x86_64"
# avdmanager and the emulator look for virtual devices in different folders when XDG_CONFIG_HOME is set.
work=$(mktemp -d)
export ANDROID_AVD_HOME="$work/avd"
mkdir -p "$ANDROID_AVD_HOME"
PATH="$ANDROID_HOME/cmdline-tools/latest/bin:$ANDROID_HOME/emulator:$ANDROID_HOME/platform-tools:$PATH"

[ -w /dev/kvm ] || sudo chmod 666 /dev/kvm
sdkmanager --install emulator platform-tools "$image" > /dev/null
echo no | avdmanager create avd --force --name kamo-check --package "$image" > /dev/null
emulator -avd kamo-check -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect \
    -dns-server 8.8.8.8,1.1.1.1 \
    > "$work/emulator.log" 2>&1 &
emulator=$!
cleanup() {
    adb emu kill > /dev/null 2>&1 || true
    kill "$emulator" 2> /dev/null || true
    wait "$emulator" 2> /dev/null || true
    rm -rf "$work"
}
trap cleanup EXIT
for _ in $(seq 150); do
    kill -0 "$emulator" 2> /dev/null || break
    [ "$(timeout 10 adb shell getprop sys.boot_completed 2> /dev/null | tr -d '\r')" = 1 ] && { booted=1; break; }
    sleep 2
done
if [ "${booted:-0}" != 1 ]; then
    echo "::error::the emulator did not start"
    tail -n 40 "$work/emulator.log"
    exit 1
fi
adb root > /dev/null   # to start the game's screen, which is not exported, without a ROM
sleep 3
adb wait-for-device

in_app() { adb shell run-as "$app" "$@"; }
fail() {
    echo "::error::$1"
    in_app cat files/android-runtime.log || true
    adb logcat -d -t 60 '*:S' SDL:V KAMO:V AndroidRuntime:E System.err:W libc:F linker:F DEBUG:F || true
    exit 1
}

adb install -r "$apk" > /dev/null
adb logcat -c
# The emulator's own network comes up after its screen, and sometimes only once its Wi-Fi restarts.
online() { timeout 20 adb shell 'echo | nc -w 8 api.github.com 443' > /dev/null 2>&1; }
for i in $(seq 24); do
    online && { network=1; break; }
    [ $((i % 8)) = 0 ] && adb shell 'svc wifi disable; sleep 2; svc wifi enable'
    sleep 5
done
if [ "${network:-0}" != 1 ]; then
    adb shell 'ip route; ping -c 1 -W 5 8.8.8.8; ping -c 1 -W 5 api.github.com' || true
    fail "the emulator itself has no network"
fi

# GitHub's limit for one address (403, 429) counts as its answer: its own machines share theirs.
for _ in 1 2 3; do
    adb shell am start -W -n "$app/org.gbarecomp.GbaGameActivity" > /dev/null
    for _ in $(seq 15); do
        line=$(in_app cat files/android-runtime.log 2> /dev/null |
            grep -E "KAMO: (latest release|could not check for updates)" | tr -d '\r' || true)
        [ -n "$line" ] && break
        sleep 2
    done
    echo "${line:-KAMO said nothing about updates}"
    grep -qE "latest release [0-9]|server answered (403|429)$" <<< "$line" && { answered=1; break; }
    adb shell am force-stop "$app"
    sleep 10
done
[ "${answered:-0}" = 1 ] || fail "the menu got no answer about the latest release"
sleep 3
[ -n "$(adb shell pidof "$app")" ] || fail "KAMO closed by itself"
echo "the menu is open and GitHub answered it"

# As the app starts it: from its libraries' folder, in a folder of its own. Without a ROM the game
# stops at it, and that is far enough: everything before it needed neither Java nor a window.
libraries=$(adb shell dumpsys package "$app" | sed -n 's/.*legacyNativeLibraryDir=//p' | head -n 1 | tr -d '\r')
output=$(in_app sh -c "'mkdir -p files/check && cd files/check && $libraries/x86_64/libkamo_performance.so \
    ../variants/b8kp/game.toml --performance-test --rom missing.gba --no-window --volume 0 \
    --frames 600 --save test.sav --state-dir . 2>&1; echo exit=\$?'" || true)
echo "$output"
grep -q "ROM resolution failed" <<< "$output" && grep -q "exit=1" <<< "$output" ||
    fail "the performance test's program did not reach the game"
echo "the performance test's program reaches the game"
