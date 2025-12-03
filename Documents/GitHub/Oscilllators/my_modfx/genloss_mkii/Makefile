# #############################################################################
# Minilogue XD ModFX Makefile
# #############################################################################

PLATFORMDIR ?= $(abspath ../../logue-sdk/platform/minilogue-xd)
PROJECTDIR := .
INSTALLDIR ?= $(PROJECTDIR)

# Include project specific definition
include ./project.mk

# #############################################################################
# Toolchain and SDK paths
# #############################################################################

TOOLSDIR ?= $(PLATFORMDIR)/../../tools
EXTDIR ?= $(PLATFORMDIR)/../ext
CMSISDIR ?= $(EXTDIR)/CMSIS/CMSIS
LDDIR ?= $(PROJECTDIR)/ld

# #############################################################################
# Compiler / Linker settings
# #############################################################################

MCU := cortex-m4
MCU_MODEL := STM32F401xC

GCC_TARGET := arm-none-eabi-
GCC_BIN_PATH ?= /opt/homebrew/bin

CC   := $(GCC_BIN_PATH)/$(GCC_TARGET)gcc
CXXC := $(GCC_BIN_PATH)/$(GCC_TARGET)g++
LD   := $(GCC_BIN_PATH)/$(GCC_TARGET)gcc
CP   := $(GCC_BIN_PATH)/$(GCC_TARGET)objcopy
AS   := $(GCC_BIN_PATH)/$(GCC_TARGET)gcc -x assembler-with-cpp
AR   := $(GCC_BIN_PATH)/$(GCC_TARGET)ar
OD   := $(GCC_BIN_PATH)/$(GCC_TARGET)objdump
SZ   := $(GCC_BIN_PATH)/$(GCC_TARGET)size
ZIP  := /usr/bin/zip

HEX  := $(CP) -O ihex
BIN  := $(CP) -O binary

RULESPATH := $(LDDIR)
LDSCRIPT := $(LDDIR)/usermodfx.ld

# Flags
DDEFS := -D$(MCU_MODEL) -DCORTEX_USE_FPU=TRUE -DARM_MATH_CM4 -D__FPU_PRESENT
COPT := -std=c11 -mstructure-size-boundary=8
CXXOPT := -std=c++11 -fno-rtti -fno-exceptions -fno-non-call-exceptions
LDOPT := -Xlinker --just-symbols=$(LDDIR)/main_api.syms

CWARN := -W -Wall -Wextra
CXXWARN :=

FPU_OPTS := -mfloat-abi=hard -mfpu=fpv4-sp-d16 -fsingle-precision-constant -fcheck-new

OPT := -g -Os -mlittle-endian $(FPU_OPTS)
TOPT := -mthumb -mno-thumb-interwork -DTHUMB_NO_INTERWORKING -DTHUMB_PRESENT

MCFLAGS   := -mcpu=$(MCU)
ASFLAGS   = $(MCFLAGS) -g $(TOPT) $(ADEFS)
CFLAGS    = $(MCFLAGS) $(TOPT) $(OPT) $(COPT) $(CWARN) $(DEFS)
CXXFLAGS  = $(MCFLAGS) $(TOPT) $(OPT) $(CXXOPT) $(CXXWARN) $(DEFS)
LDFLAGS   := $(MCFLAGS) $(TOPT) $(OPT) -nostartfiles -Wl,-Map=./$(PROJECT).map,--cref,--no-warn-mismatch,--library-path=$(RULESPATH),--script=$(LDSCRIPT) $(LDOPT)

# #############################################################################
# Targets
# #############################################################################

PKGARCH := $(PROJECT).mnlgxdunit
MANIFEST := manifest.json
PAYLOAD := payload.bin

BUILDDIR := $(PROJECTDIR)/build
OBJDIR := $(BUILDDIR)/obj
LSTDIR := $(BUILDDIR)/lst

CSRC := $(PROJECTDIR)/tpl/_unit.c $(UCSRC)
CXXSRC := $(UCXXSRC)

vpath %.c $(sort $(dir $(CSRC)))
vpath %.cpp $(sort $(dir $(CXXSRC)))

COBJS := $(addprefix $(OBJDIR)/, $(notdir $(CSRC:.c=.o)))
CXXOBJS := $(addprefix $(OBJDIR)/, $(notdir $(CXXSRC:.cpp=.o)))
OBJS := $(COBJS) $(CXXOBJS)

DINCDIR := $(PROJECTDIR)/inc \
           $(PROJECTDIR)/inc/api \
           $(PLATFORMDIR)/inc \
           $(PLATFORMDIR)/inc/dsp \
           $(PLATFORMDIR)/inc/utils \
           $(CMSISDIR)/Include

INCDIR := $(patsubst %,-I%,$(DINCDIR) $(UINCDIR))
DEFS := $(DDEFS) $(UDEFS)

# Rules
all: $(OBJS) $(BUILDDIR)/$(PROJECT).elf $(BUILDDIR)/$(PROJECT).bin $(BUILDDIR)/$(PKGARCH)
	@echo "BUILDDIR is $(BUILDDIR)"

$(OBJDIR)/%.o: %.c
	@mkdir -p $(OBJDIR) $(LSTDIR)
	@echo Compiling $<
	@$(CC) -c $(CFLAGS) -I. $(INCDIR) $< -o $@

$(OBJDIR)/%.o: %.cpp
	@mkdir -p $(OBJDIR) $(LSTDIR)
	@echo Compiling $<
	@$(CXXC) -c $(CXXFLAGS) -I. $(INCDIR) $< -o $@

$(BUILDDIR)/$(PROJECT).elf: $(OBJS)
	@echo Linking $@
	@$(LD) $(OBJS) $(LDFLAGS) -o $@

$(BUILDDIR)/$(PROJECT).bin: $(BUILDDIR)/$(PROJECT).elf
	@echo Creating Binary $@
	@$(BIN) $< $@

$(BUILDDIR)/$(PKGARCH): $(BUILDDIR)/$(PROJECT).bin
	@echo Packaging $@
	@mkdir -p $(BUILDDIR)/$(PROJECT)
	@cp -a $(PROJECTDIR)/$(MANIFEST) $(BUILDDIR)/$(PROJECT)/
	@cp -a $(BUILDDIR)/$(PROJECT).bin $(BUILDDIR)/$(PROJECT)/$(PAYLOAD)
	@cd $(BUILDDIR) && $(ZIP) -r -m -q $(PROJECT).zip $(PROJECT)
	@mv $(BUILDDIR)/$(PROJECT).zip $(PROJECTDIR)/$(PKGARCH)
	@echo "Built $(PROJECTDIR)/$(PKGARCH)"

clean:
	rm -rf $(BUILDDIR) $(PKGARCH)

.PHONY: all clean
