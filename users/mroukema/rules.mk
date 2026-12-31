VPATH += 	$(USER_PATH)/defs

SRC += 		$(USER_PATH)/mroukema.c \
			$(USER_PATH)/lib/custom_keycodes.c \
			$(USER_PATH)/lib/instant_tap_toggle.c \
			$(USER_PATH)/lib/keymap_combos.c

INTROSPECTION_KEYMAP_C = keyrecords/tap_dances.c

ifeq ($(strip $(OS_DETECTION_ENABLE)), yes)
	OPT_DEFS+=-DOS_DETECTION
endif

ifneq ($(PLATFORM),CHIBIOS)
    LTO_ENABLE = yes               # Enable link time optimization
endif

ifeq ($(strip $(HUD_ENABLE)), yes)
    RAW_ENABLE = yes
    OPT_DEFS += -DHUD_ENABLE
    SRC += $(USER_PATH)/hud/hud.c \
           $(USER_PATH)/hud/hud_protocol.c \
           $(USER_PATH)/hud/hud_crypto.c
endif
