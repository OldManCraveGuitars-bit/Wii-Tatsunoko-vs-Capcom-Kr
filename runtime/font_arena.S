/* Standalone font metadata reservation. Integrated subtitle builds replace
 * these two setter branches with their existing, equally bounded reservation.
 */
.section .text.font_arena,"ax",@progbits
.global tvc_font_mem1_lo
tvc_font_mem1_lo:
    lis 4,0x805a
    ori 4,4,0
    cmplw 3,4
    bge 1f
    stw 4,-0x79e8(13)
    blr
1:  stw 3,-0x79e8(13)
    blr
