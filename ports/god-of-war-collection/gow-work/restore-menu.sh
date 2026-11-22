#!/bin/bash
sudo -n systemctl start emulationstation
sleep 2
systemctl is-active emulationstation
