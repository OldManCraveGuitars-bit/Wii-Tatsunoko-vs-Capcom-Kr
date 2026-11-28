/* Exact STKJ08 Wii SDK FIFO stores, with unchanged CR/LR and original store.
 * Use only after guarding these instruction words against the original DOL.
 */
.section .text.gpuobserve,"ax",@progbits
.global tvc_gpu_note_alpha
tvc_gpu_note_alpha:
    stw 9,-32768(8)
    lis 12,tvc_gpu_observed@ha
    addi 12,12,tvc_gpu_observed@l
    stw 9,0(12)
    lwz 11,8(12)
    ori 11,11,1
    stw 11,8(12)
    lis 12,0x8020
    ori 12,12,0xe86c
    mtctr 12
    bctr
.global tvc_gpu_note_fog
tvc_gpu_note_fog:
    stw 9,-32768(4)
    lis 12,tvc_gpu_observed@ha
    addi 12,12,tvc_gpu_observed@l
    stw 9,4(12)
    lwz 11,8(12)
    ori 11,11,2
    stw 11,8(12)
    lis 12,0x8020
    ori 12,12,0xec78
    mtctr 12
    bctr
