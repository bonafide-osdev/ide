MODULE_NAME = ide
C_CODE = main.c ide_detect.c ide_helpers.c ide_hd.c interrupt.c read_write.c
ASM_CODE = 
CLEAN = 
ALL_TARGETS =

include $(BUILD_HELPERS)/Makefile.user
