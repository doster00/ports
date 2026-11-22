// Wii Remote stack. Layers in the SDK, bottom to top: IOS Bluetooth device -> HCI -> BTE/BTA (Bluetooth
// host stack, with its own GKI buffers) -> WUD (device driver) -> WPAD (controller state) -> KPAD
// (filtered input for the game). There is no Bluetooth here: the stack must be cut above the HCI.
//
// STAGE 0 (exploration): skip the stack bring-up entirely, to see what the game asks next.
#include "hle.h"

HLE(804e9f90) /* Bluetooth stack init + wait until it reports ready (waits on r13-30936 for an HCI event) */
{
    hle_note_once("Bluetooth stack bring-up (fn_804e9f90) skipped");
    (void)c;                   // nothing: no Bluetooth hardware, so no HCI events will ever arrive
}

HLE(804d9aa0) /* s8 WPADGetStatus(void): library state byte at 0x805d15a8; the game waits for 3 ("set up") */
{
    // STAGE 0: always ready, no remote connected (WPADProbe-style queries then say "no controller")
    RET(3);
}
