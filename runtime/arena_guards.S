/* Preserve r3 and LR. The original setters only write their arena variable.
 * Both MEM1 setter aliases are redirected to the first entry.
 */
#ifndef MEM1_END
#error MEM1_END required
#endif
#ifndef MEM2_END
#error MEM2_END required
#endif
.section .text.arena,"ax",@progbits
.global tvc_mem1_lo
.global tvc_mem2_lo
tvc_mem1_lo:
    lis 4,MEM1_END@h
    ori 4,4,MEM1_END@l
    cmplw 3,4
    bge 1f
    stw 4,-0x79e8(13)
    blr
1:  stw 3,-0x79e8(13)
    blr
tvc_mem2_lo:
    lis 4,MEM2_END@h
    ori 4,4,MEM2_END@l
    cmplw 3,4
    bge 2f
    stw 4,-0x79e4(13)
    blr
2:  stw 3,-0x79e4(13)
    blr
