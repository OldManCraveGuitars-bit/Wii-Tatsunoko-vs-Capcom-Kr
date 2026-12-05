.macro preserve_then helper,original
    stwu 1,-160(1)
    stw 0,136(1)
    mflr 0
    stw 0,164(1)
    stmw 3,16(1)
    mfcr 0
    stw 0,140(1)
    mfxer 0
    stw 0,144(1)
    mfctr 0
    stw 0,148(1)
    bl \helper
    lwz 0,148(1)
    mtctr 0
    lwz 0,144(1)
    mtxer 0
    lwz 0,140(1)
    mtcr 0
    lmw 3,16(1)
    lwz 0,164(1)
    mtlr 0
    lwz 0,136(1)
    addi 1,1,160
    b \original
.endm
.section .text.delete_entry,"ax"
.global tvc_common_ui_register
tvc_common_ui_register:
    preserve_then tvc_prepare_common_ui,tvc_native_register
.global tvc_common_ui_delete
tvc_common_ui_delete:
    preserve_then tvc_prepare_common_ui_delete,tvc_native_delete
