# The XMB's own toolkit is a library called scePaf. The PSPSDK has no complete
# file for it, so this tells the PSP which of its functions we want, by number.
	.set noreorder

#include "pspstub.s"

	STUB_START "scePaf",0x40090000,0x000F0005
	STUB_FUNC  0xAA489EF3,pafDrawPicture
	STUB_FUNC  0xA5A74AC1,pafSetColor
	STUB_FUNC  0x230FCEAB,pafFinishFrame
	STUB_FUNC  0x98C5D295,pafSetStyle
	STUB_FUNC  0x02F45132,pafGetStyle
	STUB_FUNC  0x3874A5F8,pafGetText
	STUB_FUNC  0x704EA77E,pafEnable
	STUB_FUNC  0xC53F5657,pafDisable
	STUB_FUNC  0xD67BA6DC,pafDrawArray
	STUB_FUNC  0xFFD81E02,pafTexMode
	STUB_FUNC  0x705B11A8,pafTexImage
	STUB_FUNC  0x5E283FF2,pafTexFunc
	STUB_FUNC  0xC53494EF,pafTexFilter
	STUB_FUNC  0xB9585AF5,pafShadeModel
	STUB_FUNC  0x6627722D,pafBlendFunc
	STUB_END
