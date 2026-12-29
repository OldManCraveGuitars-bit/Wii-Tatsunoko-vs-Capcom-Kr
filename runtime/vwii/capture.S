/* Keep the original GXCopyDisp destination. The game's original branch
   already sets LR. Re-emit the displaced prologue and leave r3/r4 intact. */
.section .capture,"ax",@progbits
.global capture
capture:
    mflr 0
    lis 12,0x8059
    stw 3,-8308(12)
    li 11,0
    stw 11,-8304(12)
    b resume_copy
