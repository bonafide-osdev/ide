C_CODE = main.c ide_detect.c ide_helpers.c
ASM_CODE = 
CLEAN = ide.bin

all: ide.bin

USER_BIN_FILE = ide
INSTALL_BINS = ide.bin

include $(BUILD_HELPERS)/Makefile.common
include $(BUILD_HELPERS)/Makefile.user
