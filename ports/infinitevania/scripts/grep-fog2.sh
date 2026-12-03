#!/bin/bash
cd ~/gk/infinitevania/decomp
sed -n 110,156p ForestAtmosphereFog2D.cs
echo ==== MapController
sed -n 214,240p MapController.cs; sed -n 700,720p MapController.cs
echo ==== LavaRising
sed -n 35,50p LavaRisingFovController.cs
