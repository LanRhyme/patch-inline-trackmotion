#!/system/bin/sh
MODDIR=${0%/*}
LOG=/data/local/tmp/inline-patch.log

# Wait for boot
while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 1; done
sleep 5

echo "=== Inline trackMotion patch $(date) ===" >> $LOG

# Find system_server PID
SS_PID=$(pidof system_server)
if [ -z "$SS_PID" ]; then
    echo "system_server not found" >> $LOG
    exit 1
fi
echo "system_server PID: $SS_PID" >> $LOG

# Run the patcher (auto-finds r-xp base from /proc/pid/maps)
$MODDIR/system/bin/patch-inline $SS_PID >> $LOG 2>&1
RESULT=$?
echo "patcher exit: $RESULT" >> $LOG

# Verify
$MODDIR/system/bin/../../system/bin/verify2 (won't work, skip)
echo "=== Done ===" >> $LOG
