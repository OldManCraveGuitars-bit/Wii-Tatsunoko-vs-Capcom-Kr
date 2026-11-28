.section .text
.global tvc_voice_bank_call
.type tvc_voice_bank_call,@function
tvc_voice_bank_call:
    /* Original 80190fec frame: +8 holds sprintf's actual .whd filename. */
    addi 5,1,8
    b tvc_voice_bank
.size tvc_voice_bank_call,.-tvc_voice_bank_call
