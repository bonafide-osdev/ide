MODULE_NAME = ide
C_CODE = main.c ide_detect.c ide_helpers.c ide_hd.c interrupt.c requests.c system.c disks.c cd.c
ASM_CODE = 
CLEAN = 
ALL_TARGETS =

LDOPTS = $(STAGING)/lib/libdevmgr.a
ALL_OBJS = $(STAGING)/lib/libdevmgr.a

include $(BUILD_HELPERS)/Makefile.user
