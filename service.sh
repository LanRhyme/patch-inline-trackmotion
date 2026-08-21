#!/system/bin/sh
MODDIR=${0%/*}
LOG=/data/local/tmp/inline-patch.log
LAST_SS_PID=""

log() {
	echo "[$(date '+%Y-%m-%d %H:%M:%S')] $1" >>$LOG
}

# Wait for boot
while [ "$(getprop sys.boot_completed)" != "1" ]; do sleep 1; done
sleep 5

log "=== Service started ==="

while true; do
	SS_PID=$(pidof system_server)

	if [ -z "$SS_PID" ]; then
		sleep 5
		continue
	fi

	# If system_server restarted (PID changed), re-apply patch
	if [ "$SS_PID" != "$LAST_SS_PID" ]; then
		log "system_server PID changed: $LAST_SS_PID -> $SS_PID"
		LAST_SS_PID=$SS_PID

		# Wait for system_server to fully initialize
		sleep 3

		# Check if patch is already applied
		RXP=$(cat /proc/$SS_PID/maps 2>/dev/null | grep "libinputflinger" | grep "r-xp" | head -1 | cut -d'-' -f1)
		if [ -z "$RXP" ]; then
			log "libinputflinger not found for PID $SS_PID"
			continue
		fi

		# Calculate patch address (file offset 0x22a798, segment offset 0x1c8000)
		# Use printf for 64-bit hex math
		PATCH_ADDR=$(printf "0x%x" $(($((16#${RXP})) + 0x62798)))

		# Read current instruction
		CURRENT=$(dd if=/proc/$SS_PID/mem bs=1 skip=$(($PATCH_ADDR)) count=4 2>/dev/null | xxd -p)

		if [ "$CURRENT" = "201f03d5" ]; then
			log "Patch already applied for PID $SS_PID"
			continue
		fi

		# Apply patch
		log "Applying patch to PID $SS_PID at $PATCH_ADDR"
		$MODDIR/system/bin/patch-inline $SS_PID >>$LOG 2>&1
		RESULT=$?
		log "patcher exit: $RESULT"

		if [ "$RESULT" = "0" ]; then
			# Verify
			VERIFY=$(dd if=/proc/$SS_PID/mem bs=1 skip=$(($PATCH_ADDR)) count=4 2>/dev/null | xxd -p)
			if [ "$VERIFY" = "201f03d5" ]; then
				log "Patch verified OK"
			else
				log "Patch verification FAILED: $VERIFY"
			fi
		fi
	fi

	sleep 10
done
