#!/bin/bash
cd ~/gk/pmu-main/runtime/jni
sed -n 1,40p up_services.c
echo ======
grep -n "rv_flow\|GTASK\|addOnSuccessListener\|addOnFailureListener\|addOnCompleteListener\|onFailure\|onSuccess\|onComplete\|isSuccessful\|getResult\|AuthenticationResult" up_services.c | head -60
