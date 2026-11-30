#!/bin/bash
O="-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR"
for cfg in "X=0" "GXV_INFLIGHT=2" "GXV_VSYNC=0" "GXV_INFLIGHT=2 GXV_VSYNC=0"; do
  ssh $O ark@$CONSOLE_IP "/tmp/vgxrun.sh 70 $cfg; grep -E 'rate:|scene ->' /tmp/vgxrun.log | tail -9 | sed 's/^/  /'" > /tmp/r.txt 2>&1
  echo "== $cfg"; grep -E "rate|STAGE" /tmp/r.txt | tail -6
done
