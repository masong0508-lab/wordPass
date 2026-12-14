#---------------------------------------------------------------------------------
# wordPass - Nintendo DS homebrew (devkitARM + libnds)
#---------------------------------------------------------------------------------
.SUFFIXES:

# `make check` (native rule tests) and `make dict` run without devkitARM
NATIVE_GOALS := check check-lockdown-ramp dict pools variants guide guide-check songs music-render music-check bot bot-run
ifneq ($(MAKECMDGOALS),)
ifeq ($(filter-out $(NATIVE_GOALS),$(MAKECMDGOALS)),)
NATIVE := 1
endif
endif

ifndef NATIVE
ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif
endif

GAME_TITLE     := wordPass
GAME_SUBTITLE1 := crack the pass, save the library
GAME_SUBTITLE2 := homebrew

ifndef NATIVE
include $(DEVKITARM)/ds_rules
endif

TARGET   := wordPass
BUILD    := build
SOURCES  := source
INCLUDES := include
DATA     := data
GRAPHICS :=
AUDIO    :=
ICON     :=
NITRO    := nitrofiles

ARCH := -march=armv5te -mtune=arm946e-s

CFLAGS   := -g -Wall -Wextra -Wshadow -O2 -ffunction-sections -fdata-sections\
            $(ARCH) $(INCLUDE) -DARM9
# An opt-in engineering build packages only small experimental Russian/
# Ukrainian resource fixtures and exposes separate DEMO menu choices.
# The regular ROM keeps its 11-language picker and settings format.
# The integrated development candidate must use the real, validated source
# packs. Never silently promote the small engineering fixture vocabulary.
ifneq ($(strip $(NATIVE_GROWTH_DIR)),)
ifneq ($(WP_21_MAIN),1)
$(error NATIVE_GROWTH_DIR requires WP_21_MAIN=1)
endif
CFLAGS += -DWP_NATIVE_GROWTH -DWP_NATIVE_LONG_WORDS
endif
ifeq ($(WP_21_MAIN),1)
override WP_20_MAIN := 1
CFLAGS += -DWP_21_MAIN -DWP_NATIVE_HUNT
ifneq ($(strip $(LATIN_GROWTH_DIR)),)
CFLAGS += -DWP_LATIN_GROWTH
endif
ifneq ($(strip $(EN_FI_GROWTH_DIR)),)
ifeq ($(strip $(LATIN_GROWTH_DIR)),)
$(error EN_FI_GROWTH_DIR requires the existing LATIN_GROWTH_DIR)
endif
CFLAGS += -DWP_EN_FI_GROWTH
endif
ifeq ($(WP_LONG_INVENTORY),1)
ifeq ($(strip $(EN_FI_GROWTH_DIR)),)
$(error WP_LONG_INVENTORY requires both source candidate directories)
endif
CFLAGS += -DWP_LONG_INVENTORY
endif
endif
ifeq ($(WP_20_MAIN),1)
override WP_CJK_MAIN := 1
CFLAGS += -DWP_20_MAIN
endif
ifeq ($(WP_CJK_MAIN),1)
override WP_CYR_MAIN := 1
ifeq ($(strip $(CJK_ASSETS_DIR)),)
$(error WP_CJK_MAIN requires CJK_ASSETS_DIR with generated CJK packs)
endif
CJK_PACKS := 0.bin 1.bin 2.bin
ifeq ($(WP_20_MAIN),1)
CJK_PACKS += 3.bin 4.bin 5.bin 6.bin
endif
ifeq ($(WP_21_MAIN),1)
CJK_PACKS += 7.bin
endif
CFLAGS += -DWP_CJK_MAIN
endif
ifeq ($(WP_CYR_MAIN),1)
ifeq ($(strip $(CYR_EXTERNAL_DIR)),)
$(error WP_CYR_MAIN requires CYR_EXTERNAL_DIR containing sourced RU/UK packs)
endif
override WP_CYR_PREVIEW := 1
CFLAGS += -DWP_CYR_MAIN
endif
ifeq ($(WP_CYR_PREVIEW),1)
CFLAGS += -DWP_CYR_PREVIEW
endif
# Compile an immutable revision string into both ROM flavors. Archive builds
# without .git still identify themselves as BUILD source, never a random date.
WP_BUILD_REV ?= $(shell if [ -n "$$GITHUB_SHA" ]; then printf '%.7s' "$$GITHUB_SHA"; else git rev-parse --short=7 HEAD 2>/dev/null || printf source; fi)
CFLAGS += -DWP_BUILD_REV=\"$(WP_BUILD_REV)\"
ifeq ($(WP_EXPERIMENTAL_LOCKDOWN_RAMP),1)
CFLAGS += -DWP_EXPERIMENTAL_LOCKDOWN_RAMP=1
endif
ifeq ($(WP_LONG_CLASSIC),1)
CFLAGS += -DWP_LONG_CLASSIC
endif
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS  := -g $(ARCH)
LDFLAGS   = -specs=ds_arm9.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS := -lfilesystem -lfat -lnds9

LIBDIRS := $(LIBNDS) $(PORTLIBS)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))\
                $(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)

CFILES   := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
ifneq ($(WP_LONG_INVENTORY),1)
CFILES := $(filter-out long_growth_store.c,$(CFILES))
endif
ifneq ($(WP_21_MAIN),1)
CFILES := $(filter-out native_hunt.c cyr_hunt.c,$(CFILES))
endif
ifneq ($(WP_LONG_CLASSIC),1)
CFILES := $(filter-out long_career.c,$(CFILES))
endif
ifeq ($(WP_CJK_MAIN),1)
export VPATH := $(VPATH) $(CURDIR)/experiments/cjk/source
CFILES += cjk_core.c cjk_pack.c cjk_text.c cjk_integrated.c
ifneq ($(strip $(NATIVE_GROWTH_DIR)),)
CFILES += cjk_stream.c
endif
endif
# The standard 11-language ROM must not compile or link any experimental
# Russian/Ukrainian WPD4 gameplay, dictionary, ledger or Daily modules.
# Native make check names its test sources explicitly, independently of this
# ROM object list. The opt-in DS preview retains all eight modules.
CYR_ONLY_CFILES := dict_v4.c pools_v2.c tiles_v2.c script_board.c \
                   script_rules.c script_preview.c script_ledger.c script_daily.c script_checkpoint.c
ifneq ($(WP_CYR_PREVIEW),1)
CFILES := $(filter-out $(CYR_ONLY_CFILES),$(CFILES))
endif
ifneq ($(WP_CYR_MAIN),1)
CFILES := $(filter-out script_career.c,$(CFILES))
endif
BINFILES := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

export LD := $(CC)
export OFILES_BIN := $(addsuffix .o,$(BINFILES))
export OFILES_SOURCES := $(CFILES:.c=.o)
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)
export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES)))
export INCLUDE := $(foreach dir,$(INCLUDES),-iquote $(CURDIR)/$(dir))\
                  $(foreach dir,$(LIBDIRS),-I$(dir)/include)\
                  -I$(CURDIR)/$(BUILD)
ifeq ($(WP_CJK_MAIN),1)
export INCLUDE := $(INCLUDE) -I$(CURDIR)/experiments/cjk/source -I$(abspath $(CJK_ASSETS_DIR))
endif
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

icons := $(wildcard *.bmp)
ifneq (,$(findstring icon.bmp,$(icons)))
  export GAME_ICON := $(CURDIR)/icon.bmp
endif

.PHONY: $(BUILD) clean dict pools variants check guide guide-check songs music-render music-check bot bot-run

# The ROM filesystem (NitroFS): the ten languages, lang/<code>/{dict,pools,letters}.bin, copied from data/lang so the
# source of truth stays in data/ (the copy is not committed). English is compiled in and not in it.
ifneq ($(strip $(NITRO)),)
export NITRO_FILES := $(CURDIR)/$(NITRO)
endif

$(BUILD):
	@set -e; \
	if [ "$(WP_CJK_MAIN)" = "1" ]; then \
	    for pack in $(CJK_PACKS); do \
	        source="$(CJK_ASSETS_DIR)/$$pack"; \
	        if [ ! -f "$$source" ]; then \
	            printf 'Missing required CJK pack: %s\n' "$$source" >&2; exit 1; \
	        fi; \
	    done; \
	    mkdir -p "$(NITRO)"; \
	    work=$$(mktemp -d "$(NITRO)/.cjk.XXXXXX"); \
	    trap 'rm -rf "$$work"' EXIT; \
	    mkdir "$$work/cjk"; \
	    for pack in $(CJK_PACKS); do cp "$(CJK_ASSETS_DIR)/$$pack" "$$work/cjk/"; done; \
	    if [ -n "$(strip $(NATIVE_GROWTH_DIR))" ]; then \
	        python3 experiments/cjk/stage_native_growth.py --base "$(CJK_ASSETS_DIR)" --out "$(NATIVE_GROWTH_DIR)" --verify-only; \
	        for pack in "$(NATIVE_GROWTH_DIR)"/*.cjx; do if [ -f "$$pack" ]; then cp "$$pack" "$$work/cjk/"; fi; done; \
	    fi; \
	    rm -rf "$(NITRO)/cjk"; \
	    mv "$$work/cjk" "$(NITRO)/cjk"; \
	elif [ -n "$(strip $(NITRO))" ]; then \
	    rm -rf "$(NITRO)/cjk"; \
	fi
	@mkdir -p $@
	@if [ -n "$(strip $(NITRO))" ]; then rm -rf $(NITRO)/lang && mkdir -p $(NITRO)/lang && cp -r data/lang/. $(NITRO)/lang/ && rm -f $(NITRO)/lang/manifest.txt $(NITRO)/lang/NOTICE; fi
	@if [ -n "$(strip $(NITRO))" ]; then python3 tools/lang/sanitize_retail.py $(NITRO)/lang; fi
	@if [ "$(WP_21_MAIN)" = "1" ] && [ -n "$(strip $(LATIN_GROWTH_DIR))" ]; then python3 tools/lang/stage_latin_growth.py --candidates "$(LATIN_GROWTH_DIR)" --lang-root "$(NITRO)/lang"; fi
	@if [ "$(WP_21_MAIN)" = "1" ] && [ -n "$(strip $(EN_FI_GROWTH_DIR))" ]; then python3 tools/lang/stage_en_fi_growth.py --candidates "$(EN_FI_GROWTH_DIR)" --lang-root "$(NITRO)/lang"; fi
	@if [ "$(WP_LONG_INVENTORY)" = "1" ]; then python3 tools/lang/stage_long_growth.py --latin "$(LATIN_GROWTH_DIR)" --remaining "$(EN_FI_GROWTH_DIR)" --root "$(NITRO)/lang" --out "$(BUILD)"; fi
	python3 tools/lang/compact_latin.py --builtin data/dict.bin --output $(BUILD)/dict.bin --lang-root $(NITRO)/lang
	@if [ "$(WP_CYR_PREVIEW)" = "1" ]; then \
	    if [ -n "$(strip $(CYR_EXTERNAL_DIR))" ]; then \
	        python3 tools/lang/install_cyr_preview.py --input-root "$(CYR_EXTERNAL_DIR)" --output-root "$(NITRO)/cyrpreview"; \
	    else python3 tools/lang/build_preview.py $(NITRO)/cyrpreview; fi; \
	else rm -rf $(NITRO)/cyrpreview; fi
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

# Regenerate the dictionary from a word list, marking COMMON words as the common tier:
#   make dict WORDS=tools/enable1.txt,tools/words/extra.txt COMMON=tools/common_words.txt
# WORDS takes several comma separated lists.  `make pools` rebuilds data/pools.bin (see tools/words/SOURCES.md).
WORDS  ?= tools/enable1.txt,tools/words/extra.txt,tools/words/more_open.txt
COMMON ?= tools/common_words.txt
dict:
	python3 tools/gen_dict.py $(WORDS) data/dict.bin $(COMMON)
	python3 tools/gen_dict.py --verify data/dict.bin $(WORDS) $(COMMON)

pools:
	python3 tools/gen_pools.py

variants:
	python3 tools/gen_dict.py --variants tools/words/us_only.txt tools/words/uk_only.txt data/variants.bin
	python3 tools/gen_dict.py --verify-variants data/variants.bin tools/words/us_only.txt tools/words/uk_only.txt

# Native rule tests: board.c, dict.c, pools.c, music.c, guide.c and font.c under gcc with the stubs in tools/check/stub,
# after settings.c on its own (stub fat.h, a scratch file for the card). The last line is CHECK OK.
#   make check
CHECK_SRC := tools/check/board_test.c tools/check/stubs.c source/board.c source/dict.c source/pools.c source/lang.c source/langload.c source/music.c source/songs.c source/guide.c source/font.c source/ui.c source/ui_strings.c
LANG_SRC  := tools/check/lang_test.c tools/check/stubs.c source/dict.c source/pools.c
check: check-lockdown-ramp
	mkdir -p $(BUILD)
	python3 tools/lang/stage_long_growth.py --selftest
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check/long_growth_test.c -o $(BUILD)/long_growth_check
	$(BUILD)/long_growth_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/long_growth_store_test.c source/long_growth_store.c -o $(BUILD)/long_growth_store_check
	cd $(BUILD) && ./long_growth_store_check
	mkdir -p $(BUILD)
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check/music_mix_test.c -o $(BUILD)/music_mix_check
	$(BUILD)/music_mix_check
	mkdir -p $(BUILD)
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check/prefix_cache_test.c -o $(BUILD)/prefix_cache_check
	$(BUILD)/prefix_cache_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -DWP_DICT_CACHE_QA -Itools/check/stub -Isource tools/check/dict_cache_test.c source/dict.c -o $(BUILD)/dict_cache_check
	$(BUILD)/dict_cache_check
	mkdir -p $(BUILD)
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check/lang_picker_test.c -o $(BUILD)/lang_picker_check
	$(BUILD)/lang_picker_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexperiments/cjk/source experiments/cjk/test_hunt_raster.c -o $(BUILD)/cjk_hunt_raster_check
	$(BUILD)/cjk_hunt_raster_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Isource tools/check/shelf_hud_test.c source/shelf_hud.c -o $(BUILD)/shelf_hud_check
	$(BUILD)/shelf_hud_check
	python3 tools/lang/index_long_words.py --check
	python3 tools/lang/compact_latin.py --selftest
	python3 tools/check/cjk_staging_test.py
	mkdir -p $(BUILD)
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/legendary_test.c source/legendary.c -o $(BUILD)/legendary_check
	cd $(BUILD) && ./legendary_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/shelf_variant_test.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c -o $(BUILD)/shelf_variant_check
	cd $(BUILD) && ./shelf_variant_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -DVS_TRACE_QA -Isource tools/check/shelf_input_test.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c source/shelf_input.c -o $(BUILD)/shelf_input_check
	$(BUILD)/shelf_input_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/shelf_career_test.c source/shelf_career.c -o $(BUILD)/shelf_career_check
	cd $(BUILD) && ./shelf_career_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/native_hunt_test.c source/native_hunt.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c -o $(BUILD)/native_hunt_check
	$(BUILD)/native_hunt_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/shelf_hint_test.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c source/native_hunt.c -o $(BUILD)/shelf_hint_check
	$(BUILD)/shelf_hint_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/shelf_rewards_test.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c source/native_hunt.c -o $(BUILD)/shelf_rewards_check
	$(BUILD)/shelf_rewards_check
	@mkdir -p $(BUILD)
	gcc -std=gnu11 -Wall -Wextra -Wshadow -I tools/check/stub -I source -DCFG_PATH='"$(BUILD)/settings_test.cfg"' \
	    tools/check/settings_test.c source/settings.c -Wl,--wrap=rename,--wrap=fwrite,--wrap=remove -o $(BUILD)/settings_check
	$(BUILD)/settings_check
	gcc -std=gnu11 -Wall -Wextra -Wshadow -I tools/check/stub -I source $(LANG_SRC) -o $(BUILD)/lang_check
	$(BUILD)/lang_check
	gcc -std=gnu11 -Wall -Wextra -Wshadow -I tools/check/stub -I source tools/check/ui_test.c source/ui.c source/ui_strings.c -o $(BUILD)/ui_check
	$(BUILD)/ui_check
	gcc -std=gnu11 -Wall -Wextra -Werror -I source tools/check/build_info_test.c -o $(BUILD)/build_info_retail_check
	$(BUILD)/build_info_retail_check
	gcc -std=gnu11 -Wall -Wextra -Werror -I source -DWP_CYR_PREVIEW -DWP_BUILD_REV='"123abcd"' -DBUILD_INFO_TEST_OVERRIDE tools/check/build_info_test.c -o $(BUILD)/build_info_preview_check
	$(BUILD)/build_info_preview_check
	gcc -std=gnu11 -Wall -Wextra -Wshadow -I tools/check/stub -I source tools/check/font_utf8_test.c source/font.c -o $(BUILD)/font_utf8_check
	$(BUILD)/font_utf8_check
	python3 tools/lang/dict_v4.py --selftest $(BUILD)
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/dict_v4_test.c source/dict_v4.c -o $(BUILD)/dict_v4_check
	$(BUILD)/dict_v4_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpd4_uk_apostrophe.bin
	python3 tools/lang/tiles_v2.py --selftest $(BUILD)
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/tiles_v2_test.c source/tiles_v2.c source/dict_v4.c -o $(BUILD)/tiles_v2_check
	$(BUILD)/tiles_v2_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpl2_ru.bin $(BUILD)/wpl2_uk.bin
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/cyr_hunt_test.c source/cyr_hunt.c source/native_hunt.c source/shelf_variant.c source/shelf_progress.c source/shelf_bonus.c source/dict_v4.c source/tiles_v2.c -o $(BUILD)/cyr_hunt_check
	$(BUILD)/cyr_hunt_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk_apostrophe.bin $(BUILD)/wpl2_ru.bin $(BUILD)/wpl2_uk.bin
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_board_test.c source/script_board.c source/tiles_v2.c source/dict_v4.c source/pools_v2.c -o $(BUILD)/script_board_check
	$(BUILD)/script_board_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpl2_ru.bin $(BUILD)/wpl2_uk.bin
	python3 tools/lang/pools_v2.py --selftest $(BUILD)
	python3 tools/lang/sanitize_retail.py --selftest
	python3 tools/lang/check_cyr_seeds.py
	python3 tools/lang/audit_sourced_cyr.py --out $(BUILD)/cyr-editorial-preview
	python3 tools/lang/fetch_cyr_upstream.py --selftest
	python3 tools/lang/import_cyr_hunspell.py --selftest $(BUILD)/cyr-source-intake
	python3 tools/lang/install_cyr_preview.py --selftest $(BUILD)/cyr-pack-install
	python3 tools/lang/build_preview.py $(BUILD)/cyrpreview
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/pools_v2_test.c source/pools_v2.c source/dict_v4.c -o $(BUILD)/pools_v2_check
	$(BUILD)/pools_v2_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpp2_ru.bin $(BUILD)/wpp2_uk.bin
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_pass_test.c source/script_board.c source/pools_v2.c source/tiles_v2.c source/dict_v4.c -o $(BUILD)/script_pass_check
	$(BUILD)/script_pass_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpl2_ru.bin $(BUILD)/wpl2_uk.bin $(BUILD)/wpp2_ru.bin $(BUILD)/wpp2_uk.bin
	# Verify expanded source-backed 161-word test pools in the actual C board parser.
	$(BUILD)/script_pass_check $(BUILD)/cyr-source-intake/ru/dict.bin $(BUILD)/cyr-source-intake/uk/dict.bin $(BUILD)/cyr-source-intake/ru/tiles.bin $(BUILD)/cyr-source-intake/uk/tiles.bin $(BUILD)/cyr-source-intake/ru/pools.bin $(BUILD)/cyr-source-intake/uk/pools.bin
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_fire_test.c source/script_rules.c source/script_board.c source/pools_v2.c source/tiles_v2.c source/dict_v4.c -o $(BUILD)/script_fire_check
	$(BUILD)/script_fire_check $(BUILD)/wpd4_ru.bin $(BUILD)/wpd4_uk.bin $(BUILD)/wpl2_ru.bin $(BUILD)/wpl2_uk.bin $(BUILD)/wpp2_ru.bin $(BUILD)/wpp2_uk.bin
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_career_test.c source/script_career.c source/script_daily.c -o $(BUILD)/script_career_check
	$(BUILD)/script_career_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Werror -DWP_CJK_MAIN -I source tools/check/cjk_records_test.c source/script_career.c source/script_daily.c -o $(BUILD)/cjk_records_check
	$(BUILD)/cjk_records_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Werror -DWP_CJK_MAIN -DWP_20_MAIN -I source tools/check/cjk_records_test.c source/script_career.c source/script_daily.c -o $(BUILD)/extended_records_check
	$(BUILD)/extended_records_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Werror -DWP_CJK_MAIN -DWP_20_MAIN -DWP_21_MAIN -I source tools/check/cjk_records_test.c source/script_career.c source/script_daily.c -o $(BUILD)/all_records_check
	$(BUILD)/all_records_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Werror -DWP_CYR_MAIN -DWP_CJK_MAIN -DWP_20_MAIN -DWP_21_MAIN -Itools/check/stub -Isource tools/check/greek_career_migration_test.c source/script_career.c source/script_daily.c -o $(BUILD)/greek_career_check
	$(BUILD)/greek_career_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexperiments/cjk/source experiments/cjk/test_daily_compatibility.c experiments/cjk/source/cjk_core.c -o $(BUILD)/cjk_daily_check
	$(BUILD)/cjk_daily_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -DCJ_LOOKUP_TEST -Iexperiments/cjk/source experiments/cjk/test_index.c experiments/cjk/source/cjk_core.c -o $(BUILD)/cjk_index_check
	$(BUILD)/cjk_index_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexperiments/cjk/source experiments/cjk/test_text.c experiments/cjk/source/cjk_text.c -o $(BUILD)/cjk_text_check
	$(BUILD)/cjk_text_check
	gcc -std=c11 -O2 -Wall -Wextra -Werror -DCJ_PACK_TEST_FAULTS -Iexperiments/cjk/source experiments/cjk/test_pack.c experiments/cjk/source/cjk_pack.c -Wl,--wrap=malloc,--wrap=calloc,--wrap=free,--wrap=fopen,--wrap=fclose,--wrap=fread -o $(BUILD)/cjk_pack_check
	$(BUILD)/cjk_pack_check $(BUILD)/cjk_pack_fixture.bin
	gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexperiments/cjk/source experiments/cjk/test_fire.c experiments/cjk/source/cjk_core.c -o $(BUILD)/cjk_fire_check
	$(BUILD)/cjk_fire_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -DWP_CJK_MAIN -DWP_20_MAIN -DWP_21_MAIN -Itools/check/stub/cjk_input -Iexperiments/cjk/source tools/check/cjk_input_test.c experiments/cjk/source/cjk_integrated.c experiments/cjk/source/cjk_core.c experiments/cjk/source/cjk_pack.c experiments/cjk/source/cjk_text.c source/script_career.c source/script_daily.c -o $(BUILD)/cjk_input_check
	$(BUILD)/cjk_input_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -DWP_CYR_PREVIEW -I source tools/check/script_preview_test.c source/script_preview.c source/script_rules.c source/script_board.c source/script_ledger.c source/script_daily.c source/script_checkpoint.c source/pools_v2.c source/tiles_v2.c source/dict_v4.c -o $(BUILD)/script_preview_check
	$(BUILD)/script_preview_check $(BUILD)/cyrpreview/ru/dict.bin $(BUILD)/cyrpreview/uk/dict.bin $(BUILD)/cyrpreview/ru/tiles.bin $(BUILD)/cyrpreview/uk/tiles.bin $(BUILD)/cyrpreview/ru/pools.bin $(BUILD)/cyrpreview/uk/pools.bin
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_ledger_test.c source/script_ledger.c -o $(BUILD)/script_ledger_check
	$(BUILD)/script_ledger_check
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I source tools/check/script_daily_test.c source/script_daily.c -o $(BUILD)/script_daily_check
	$(BUILD)/script_daily_check
	gcc -std=gnu11 -Wall -Wextra -Wshadow -I tools/check/stub -I source $(CHECK_SRC) -o $(BUILD)/check
	$(BUILD)/check
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -DWP_LONG_CLASSIC -Itools/check/stub -Isource tools/check/long_classic_test.c $(filter-out tools/check/board_test.c,$(CHECK_SRC)) -o $(BUILD)/long_classic_check
	$(BUILD)/long_classic_check
	gcc -std=c11 -O2 -Wall -Wextra -Wshadow -Werror -Isource tools/check/long_career_test.c source/long_career.c -o $(BUILD)/long_career_check
	cd $(BUILD) && ./long_career_check
	gcc -std=gnu11 -O1 -Wall -Wextra -Wshadow -I tools/check/stub -I source $(BOT_SRC) -lm -o $(BUILD)/bot_check
	$(BUILD)/bot_check --selftest
	python3 tools/music/build_songs.py --check || (echo 'source/songs.c is not what tools/music/songs_src.py generates: run make songs'; exit 1)
	python3 tools/music/render.py --stats > /dev/null
	python3 tools/check/save_sites.py
	python3 tools/check/elf_symbols_test.py
	python3 tools/check/elf_abi_test.py
	python3 tools/check/rom_budget_test.py
	python3 tools/check/audit_rom_languages_test.py
	python3 tools/check/music_render_test.py
	python3 tools/lang/gen_ui.py --check || (echo 'source/ui_strings.[ch] are not what tools/lang/gen_ui.py generates from ui_strings.tsv: run python3 tools/lang/gen_ui.py'; exit 1)
	python3 tools/check/ui_slot_sanity.py
	python3 tools/lang/check_translation_quality.py
	python3 tools/lang/check_translation_quality.py --selftest

# The balance bot (tools/check/bot.c): plays the real rules code headlessly with a competent and a weak player model and
# prints per-shelf tables (docs/BALANCE.md). `make bot` builds build/bot; `make bot-run` runs English and the other
# languages in parallel into build/bot-<code>.md (about ten minutes). `make check` only runs its --selftest.
.PHONY: check-lockdown-ramp
check-lockdown-ramp:
	@mkdir -p $(BUILD)
	@for mode in 0 1; do \
	  gcc -std=gnu11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
	    -Itools/check/stub -Isource -DWP_EXPERIMENTAL_LOCKDOWN_RAMP=$$mode \
	    tools/check/lockdown_ramp_test.c source/board.c -Wl,--gc-sections \
	    -o $(BUILD)/lockdown-ramp-$$mode && $(BUILD)/lockdown-ramp-$$mode || exit 1; \
	done

BOT_SRC := tools/check/bot.c tools/check/stubs.c source/board.c source/dict.c source/pools.c source/lang.c source/langload.c source/music.c source/songs.c source/ui.c source/ui_strings.c
BOT_LANGS ?= en es de fr fi
bot:
	@mkdir -p $(BUILD)
	gcc -std=gnu11 -O2 -Wall -Wextra -Wshadow -I tools/check/stub -I source $(BOT_SRC) -lm -o $(BUILD)/bot

bot-run: bot
	@for l in $(BOT_LANGS); do ( $(BUILD)/bot --lang $$l $(BOT_ARGS) > $(BUILD)/bot-$$l.md ) & done; wait; cat $(addprefix $(BUILD)/bot-,$(addsuffix .md,$(BOT_LANGS)))

# The written guide (docs/GUIDE.md). `make guide` retakes every picture in docs/img by driving the ROM in the headless
# emulator (tools/emu/screens.py: needs py-desmume, Pillow and the toolchain image for the symbol lookup, not devkitARM
# itself), then checks the guide against the source and the data files. `make guide-check` runs only the check (gcc only).
#   make guide [ROM=wordPass.nds]
ROM ?= wordPass.nds
guide:
	python3 tools/emu/screens.py $(ROM)
	python3 tools/check_guide.py

guide-check:
	python3 tools/check_guide.py

# source/songs.c is generated from tools/music/analysis/*.json and tools/music/songs_src.py (deterministic; commit the result)
songs:
	python3 tools/music/build_songs.py

# docs/music/*.wav and *.mid: a software render of the same song tables (no DS needed to listen)
music-render:
	python3 tools/music/render.py

# docs/music is tracked (about 13 MB, deterministic, two seconds to render): this fails when it differs from a fresh render.
music-check:
	python3 tools/music/render_check.py

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(NITRO) $(TARGET).elf $(TARGET).nds

else

$(OUTPUT).nds: $(OUTPUT).elf $(GAME_ICON) $(wildcard $(NITRO_FILES)/lang/*.bin) $(wildcard $(NITRO_FILES)/lang/*/*.bin) $(wildcard $(NITRO_FILES)/cjk/*.bin) $(wildcard $(NITRO_FILES)/cjk/*.cjx) $(wildcard $(NITRO_FILES)/cyrpreview/*/*)
$(OUTPUT).elf: $(OFILES)
ifeq ($(WP_CJK_MAIN),1)
# Cold control paths use Thumb size optimization; keep frame renderer,
# board physics, dictionaries, audio and hot cache code at the former flags.
main.o guide.o settings.o ui.o script_preview.o script_career.o script_daily.o script_checkpoint.o cjk_core.o cjk_pack.o cjk_text.o cjk_integrated.o long_growth_store.o shelf_hud.o shelf_progress.o shelf_bonus.o shelf_career.o long_career.o: CFLAGS += -mthumb -Os
endif
$(OFILES_SOURCES) : $(HFILES)

%.bin.o %_bin.h : %.bin
	@echo $(notdir $<)
	@$(bin2o)

-include $(DEPSDIR)/*.d

endif
