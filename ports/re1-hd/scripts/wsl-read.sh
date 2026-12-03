#!/bin/bash
cd ~/re1-hd-work/RE1-Remake-Recomp
cat Makefile; echo =====RECOMP.MK; cat framework/recomp.mk | head -120; echo =====WIN32.MK; sed -n 1,200p framework/win32/win32.mk
