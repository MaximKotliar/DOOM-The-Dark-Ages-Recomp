# Written by `recomp modules`: the game's DLLs that are translated with it (framework/win64/win64.mk,
# MODULES). Change the list with that command; it writes this file again.
MODULES = nrd bink2w64
nrd_FILE = NRD.dll
nrd_OPTS = --rebase 160000000
bink2w64_FILE = bink2w64.dll
bink2w64_OPTS = --rebase 160f00000
