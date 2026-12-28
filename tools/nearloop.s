// Collision search of libbeamng.arm64.dll, offsets relative to 0x2b600. Each candidate is 16 bytes: a box position (3 ints), the owner (16 bit) and the triangle (16 bit).
// Own triangles are tested against one box (v20..v21), other cars' against a second (v22..v23); the right one is picked without a jump.
.org 0x14
  b PRE
L: ldur q18,[x19,#-0xc]
  add x19,x19,#0x10
  dup v16.8h,v18.h[6]
  cmeq v16.8h,v16.8h,v24.8h
  mov v17.16b,v16.16b
  bsl v17.16b,v20.16b,v22.16b
  bsl v16.16b,v21.16b,v23.16b
  cmgt v17.4s,v17.4s,v18.4s
  cmgt v16.4s,v18.4s,v16.4s
  orr v16.16b,v16.16b,v17.16b
  xtn v16.4h,v16.4s
  fmov x10,d16
  tst x10,#0xffffffffffff
  b.eq HIT
NEXT: cmp x19,x9
  b.lo L
  b END
.org 0x60
SAMEHIT: nop
.org 0x118
END: nop
.org 0x2dc
PRE: ldp q20,q21,[x29,#0x110]
  ldp q22,q23,[x29,#0x1b0]
  dup v24.8h,w22
  add x9,x20,#0xc
  cbnz w25,L
  mvni v20.4s,#0x80,lsl #24 // own triangles not wanted: nothing is inside this box
  b L
HIT: ldrsh w8,[x19,#-0x10]
  cmp w8,w22
  b.ne OTHERHIT
  cbnz w25,SAMEHIT
  b NEXT
.org 0x314
OTHERHIT: nop
