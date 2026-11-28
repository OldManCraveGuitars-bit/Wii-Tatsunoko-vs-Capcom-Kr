/* Replacement confined to the original CFont::GetSize 244-byte function.
 * No new RAM section, heap reservation, or changed original glyph advances.
 * SPACE_ID and PAD_ID are unused original glyph slots reserved by the builder.
 */
#ifndef SPACE_ID
#error SPACE_ID required
#endif
#ifndef PAD_ID
#error PAD_ID required
#endif
.section .text.font_size,"ax",@progbits
.global tvc_font_size
tvc_font_size:
    stwu 1,-32(1)
    mflr 0
    stw 0,36(1)
    stw 30,24(1)
    mr 30,4
    lbz 0,0(3)
    cmpwi 0,0
    beq .Lfail
    lwz 0,12(3)
    cmpwi 0,1
    beq .Ltype1
    cmpwi 0,2
    beq .Ltype2
    lfs 0,44(3)
    cmpwi 5,PAD_ID
    beq .Lzero
    cmpwi 5,SPACE_ID
    bne .Lstore
    lis 6,.Lhalf@ha
    lfs 1,.Lhalf@l(6)
    fmuls 0,0,1
    b .Lstore
.Lzero:
    fsubs 0,0,0
.Lstore:
    stfs 0,0(30)
    lfs 0,48(3)
    stfs 0,4(30)
    li 3,1
    b .Lreturn
.Ltype1:
    li 6,20
    b .Llookup
.Ltype2:
    li 6,40
.Llookup:
    lwz 0,16(3)
    cmpw 5,0
    bge .Lfail
    mullw 5,5,6
    lwz 3,60(3)
    lwzux 12,3,5
    lwz 12,16(12)
    mtctr 12
    bctrl
    lfs 0,0(3)
    stfs 0,0(30)
    lfs 0,4(3)
    stfs 0,4(30)
    li 3,1
    b .Lreturn
.Lfail:
    li 3,0
.Lreturn:
    lwz 0,36(1)
    lwz 30,24(1)
    mtlr 0
    addi 1,1,32
    blr
.balign 4
.Lhalf:
    .long 0x3f000000
