#!/bin/bash
cd ~/gk/pmu-main
grep -rn -i "sign-in\|signin\|isAuthenticated\|AuthenticationResult\|getGamesSignInClient" --include=*.c --include=*.h runtime | head -40
