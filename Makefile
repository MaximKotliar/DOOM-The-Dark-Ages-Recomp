# DOOM The Dark Ages on Recomp-Framework (framework/, target win64): a 64-bit Windows game recompiled to native arm64 macOS.
#   make gen           translate the game's exe -> gen/*.c
#   make -j8 build     build build/boot
#   make package       build/DOOMTheDarkAges.app
#   make steam-play    register the app with NightSight Recomp (NSR), the Steam Play tool (needs NotProton)
#   make runtime       compile the framework's runtime and src/ without the game (a quick check)
#   make render        compile check of the native Metal renderer alone (src/render)
#   make vk-names      regenerate src/render/rn_vk_names.h from the exe and its graphics DLLs
#
# Rendering is native Metal (src/render), Engine -> Metal as in DOOM-Eternal-Recomp, never Vulkan -> Metal: id Tech 8's
# backend is rewritten at its own functions (native.txt, patches.txt); NRI and FidelityFX are replaced at their own
# interfaces. No Vulkan loader or driver is linked or bundled (README.md, "Rendering").
FW        = framework
BUILD     = build
# orig.exe is a link to the user's DOOMTheDarkAges.exe, which is wrapped in SteamStub. What is translated and loaded
# is a copy that starts at the game's own entry point (tools/steamstub.py); the app carries it as rt_game.image.
ORIG_EXE  = orig.exe
GAME_EXE  = $(BUILD)/DOOMTheDarkAges.exe
APP_NAME  = DOOMTheDarkAges
APP_DISPLAY = DOOM The Dark Ages
BUNDLE_ID = com.example.doom-the-dark-ages-recomp
GAME_SRC  = src/game.c src/cull.c src/menu.c src/saves.c
NATIVE    = native.txt
PATCHES   = patches.txt
# id Tech 8 is compiled for AVX2: its ordinary code is VEX-encoded (framework/win64/tools/translator/avx.py)
RECOMP_AVX = 1
# store only the registers something reads at calls and returns (framework/win64/tools/translator/live_registers.py)
RECOMP_LIVE_REGS = 1
# Oodle's unpacking loops go without x86's memory order
PLAIN_MEMORY = plain_memory.txt
# the game's DLLs that are translated with it: written by `recomp modules`. They sit next to the original exe.
-include modules.mk
MODULE_EXE = $(ORIG_EXE)
# the native Metal renderer, force-loaded so its strong I_vulkan_1_dll_* entries replace the translator's stubs
EXTRA_LIBS_FORCE += $(BUILD)/librender.a
# The oldest macOS the app runs on: the renderer is Metal 4 only (rn_mtl.h), which needs macOS 26.
MACOS_MIN = 26.0
include $(FW)/win64/win64.mk
# native maths (src/cull.c): -O2, like the translated code it replaces; -O1 leaves the matrix multiply no faster
$(BUILD)/game/src/cull.o: CFLAGS += -O2
# The game's float and vector loads and stores go without x86's memory order; integer ones, and so its flags and locks,
# keep it (framework/docs/how-it-works.md, "Memory ordering"). About a tenth less CPU work a frame in the village.
# RELAX_FP=0 gives every access the full order again: try it if a crash or glitch looks like a race between threads.
# Changing it needs every translated object built again: make does not see a changed flag.
RELAX_FP ?= 1
ifeq ($(RELAX_FP),1)
GEN_CFLAGS += -DRT_RELAX_FP
endif
LDFLAGS += -mmacosx-version-min=$(MACOS_MIN) -framework CoreImage -framework ImageIO -framework MetalFX

# ---- no Vulkan at all: the framework's loader bridge (runtime/vulkan.c) is left out; every vulkan-1.dll entry is
# src/render's (a native, or a trap that logs the command and its call site) ----
FW_RT_C := $(filter-out vulkan.c,$(FW_RT_C))
RT_OBJ  := $(filter-out $(BUILD)/fw/vulkan.o,$(RT_OBJ))
APP_FLAGS += --no-vulkan --min-macos $(MACOS_MIN)

# ---- the native Metal renderer (src/render): Objective-C and C, one static library ----
RENDER_SRC = $(wildcard src/render/*.m) $(wildcard src/render/*.c)
RENDER_OBJ = $(patsubst %,$(BUILD)/render/%.o,$(notdir $(RENDER_SRC)))
RENDER_HDR = $(wildcard src/render/*.h) $(FW_HDR)
RENDER_CFLAGS = $(CFLAGS) -O2 -Isrc/render -Wall -Wno-unused-function -Wno-unused-variable \
                -Wno-unused-but-set-variable -Werror=implicit-function-declaration
$(BUILD)/render/%.m.o: src/render/%.m $(RENDER_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(RENDER_CFLAGS) -fobjc-arc -c $< -o $@
$(BUILD)/render/%.c.o: src/render/%.c $(RENDER_HDR)
	@mkdir -p $(dir $@)
	$(CC) $(RENDER_CFLAGS) -c $< -o $@
$(BUILD)/librender.a: $(RENDER_OBJ)
	rm -f $@; ar rcs $@ $^
render: $(BUILD)/librender.a
.PHONY: render

# ---- shaders: the game's SPIR-V (captured with RT_RN_SHADER_DUMP=1) -> MSL through SPIRV-Cross -> build/shaders/
# doom.metallib + manifest.txt (tools/shaders.py, as in DOOM Eternal; Apple's Metal compiler comes with Xcode).
# SHADERS=msl leaves Metal source for the app to compile instead (testing only: measured at about half the frame rate,
# and the ray tracing kernel did not finish compiling in minutes). The app also carries the tools and SPIRV-Cross, for a shader
# the engine creates that the library does not have (src/render/rn_pipeline.m, rn_shader_late).
SPIRV_DIR ?= $(HOME)/Library/Caches/DOOMTheDarkAges-recomp/spirv
SPIRV_CROSS ?= $(or $(shell command -v spirv-cross),$(lastword $(sort $(wildcard $(HOME)/VulkanSDK/*/macOS/bin/spirv-cross))))
SHADERS ?= metallib
shaders:
	python3 -I tools/shaders.py "$(SPIRV_DIR)" "$(BUILD)/shaders" $(if $(filter msl,$(SHADERS)),--source) --spirv-cross "$(SPIRV_CROSS)"
.PHONY: shaders
$(BUILD)/shadertools: tools/shaders.py tools/rt_shaders.py tools/rt_glue.py
	mkdir -p $@ && cp tools/shaders.py tools/rt_shaders.py tools/rt_glue.py $@/
	$(if $(SPIRV_CROSS),cp "$(SPIRV_CROSS)" $@/spirv-cross)
app: $(BUILD)/shadertools
APP_FLAGS += --resource $(BUILD)/shadertools
ifeq ($(SHADERS),metallib)
APP_FLAGS += --resource $(BUILD)/shaders/doom.metallib --resource $(BUILD)/shaders/manifest.txt
else
APP_FLAGS += --resource $(BUILD)/shaders/source=shaders_msl
endif

GAME_DIR = $(shell dirname "$$(readlink $(ORIG_EXE))")
VK_NAME_IMAGES = $(GAME_EXE) $(addprefix "$(GAME_DIR)"/,NRI.dll amd_fidelityfx_upscaler_vk.dll amd_fidelityfx_framegeneration_vk.dll)
vk-names: $(GAME_EXE)
	python3 -I tools/vk_names.py src/render/rn_vk_names.h $(FW)/third_party/vulkan/include $(VK_NAME_IMAGES)
.PHONY: vk-names

$(GAME_EXE): $(ORIG_EXE) tools/steamstub.py
	@mkdir -p $(dir $@)
	python3 -I tools/steamstub.py $(ORIG_EXE) $@
gen: $(GAME_EXE)
APP_FLAGS += --resource $(GAME_EXE)
app: $(GAME_EXE)

build: $(BUILD)/boot
package: app
.PHONY: build package

# Steam Play: registers the app with NightSight Recomp (NSR), the one Steam Play tool all Recomp-Framework ports share
# (framework/tools/nsr.py; Steam Play on the Mac needs NotProton). Then the game > Properties > Compatibility > Force
# the use of a specific Steam Play compatibility tool > NightSight Recomp (NSR), and Play starts the app.
APP_PATH ?= $(CURDIR)/$(BUILD)/$(APP_NAME).app
steam-play:
	python3 -I $(FW)/tools/nsr.py install
	python3 -I $(FW)/tools/nsr.py add --appid 3017860 --app "$(APP_PATH)" --pass-paths \
	    --exe 'DOOMTheDarkAges*.exe|idTechLauncher.exe' --force-exe DOOMTheDarkAges.exe \
	    --name "DOOM: The Dark Ages"
.PHONY: steam-play
