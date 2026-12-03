#!/bin/bash
cd ~/gk/infinitevania/decomp
grep -n -E "void (Update|LateUpdate|OnEnable|Awake|Start)|FogEnabled|PerformanceVisualEffectsSettings|enabled|SetActive|wisp|Wisp\(" ForestAtmosphereFog2D.cs | head -40
echo ====
sed -n 1,80p PerformanceVisualEffectsSettings.cs
echo ====
for f in LavaRisingFovController.cs MapController.cs PlayerPainSpiritAura.cs Boomwing.cs Pushable.cs LavaRisingShaker.cs; do
  echo "## $f"; grep -n -E "void (Update|LateUpdate|FixedUpdate)|FindObjectOfType" $f
done
