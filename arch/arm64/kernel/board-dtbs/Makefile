# Keep the board catalogue separate from the bootloader's DTBH image.
dtb-src := $(wildcard $(srctree)/arch/arm64/boot/dts/exynos7880-a[57]y17lte_eur_open_*.dts) \
	$(wildcard $(srctree)/arch/arm64/boot/dts/exynos7880-a5y17lte_can_open_*.dts) \
	$(wildcard $(srctree)/arch/arm64/boot/dts/exynos7880-a[57]y17lte_kor_all_*.dts)
dtb-y := $(notdir $(dtb-src:.dts=.dtb)) exynos7880-bootstrap.dtb
ifeq ($(CONFIG_EXYNOS7880_BOARD_DTBS_XZ),y)
obj-y := catalogue.o
targets += $(dtb-y) catalogue.dtb.xz catalogue.S
else
obj-y := $(dtb-y:.dtb=.dtb.o)
targets += $(dtb-y) $(dtb-y:.dtb=.dtb.S)
endif

$(addprefix $(obj)/,$(dtb-y)): $(obj)/%.dtb: $(srctree)/arch/arm64/boot/dts/%.dts FORCE
	$(call if_changed_dep,dtc)

ifeq ($(CONFIG_EXYNOS7880_BOARD_DTBS_XZ),y)
quiet_cmd_catalogue = XZ      $@
cmd_catalogue = set -e; for dtb in $(filter %.dtb,$^); do \
	cat "$$dtb"; \
	size=$$(wc -c < "$$dtb"); \
	dd if=/dev/zero bs=1 count=$$(( (8 - size % 8) % 8 )) 2>/dev/null; \
	done > $@.raw; \
	xz --stdout --check=crc32 --lzma2=dict=8MiB $@.raw > $@; \
	rm -f $@.raw

$(obj)/catalogue.dtb.xz: $(addprefix $(obj)/,$(dtb-y)) FORCE
	$(call if_changed,catalogue)

quiet_cmd_catalogue_asm = GEN     $@
cmd_catalogue_asm = size=$$(xz --robot --list "$<" | awk '$$1 == "totals" { print $$5 }'); \
	test "$$size" -gt 0 && \
	{ echo '.section .dtb.init.rodata,"a"'; \
	  echo '.incbin "$<"'; \
	  echo '.section .bss.exynos7880_dtb,"aw",%nobits'; \
	  echo '.balign 8'; \
	  echo '.global exynos7880_dtb_buffer, exynos7880_dtb_buffer_end'; \
	  echo 'exynos7880_dtb_buffer:'; \
	  echo ".skip $$size"; \
	  echo 'exynos7880_dtb_buffer_end:'; } > $@

$(obj)/catalogue.S: $(obj)/catalogue.dtb.xz FORCE
	$(call if_changed,catalogue_asm)

$(obj)/catalogue.o: $(obj)/catalogue.S FORCE
	$(call if_changed_dep,as_o_S)
else

# Eight-byte alignment is also used by the catalogue reader.
quiet_cmd_board_dtb = DTB     $@
cmd_board_dtb = (echo '.section .dtb.init.rodata,"a"'; \
	echo '.balign 8'; echo '.incbin "$<"'; echo '.balign 8') > $@

$(addprefix $(obj)/,$(dtb-y:.dtb=.dtb.S)): $(obj)/%.dtb.S: $(obj)/%.dtb
	$(call cmd,board_dtb)

$(addprefix $(obj)/,$(obj-y)): $(obj)/%.dtb.o: $(obj)/%.dtb.S FORCE
	$(call if_changed_dep,as_o_S)
endif
