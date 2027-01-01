/* PS5 NATIVO: o codigo so EXECUTA (nao pode ser lido). Textos e constantes vao para a parte dos dados. */
SECTIONS
{
	# Combine text, rodata, and eh_frame stuff
	# In case you'll ever need to get the base address of eboot.bin, you can use the &__text_start symbol.
	# No need to go through libkernel for that.
	.text : ALIGN(0x4000) {
		__text_start = .;
		# "/libexec/ld-elf.so.1"
		QUAD(0x6365786562696C2F);
		QUAD(0x2E666C652D646C2F);
		QUAD(0x00000000312E6F73);
		QUAD(0x0000000000000000);

		# original .text
		*(.text .text.*)
	}

	# tabelas do ligador (o console usa a copia que o create-fself faz): ficam depois do codigo para ele comecar em 0
	.dynsym : { *(.dynsym) }
	.gnu.hash : { *(.gnu.hash) }
	.hash : { *(.hash) }
	.dynstr : { *(.dynstr) }
	.rela.dyn : { *(.rela.dyn) }
	.rela.plt : { *(.rela.plt) }

	
	# o create-fself so cria a parte das ligacoes com o sistema (.got.plt) se existir uma .data.rel.ro; aqui so vai o que nao tem endereco
	.data.rel.ro : ALIGN(0x4000) {
		KEEP(*(.data.rel.ro.marca))
		*(.rodata .rodata.*)
	}

	.dynamic : {
		*(.dynamic);
	}

	.tls : {
		*(.tdata);
		*(.tbss);
	}

	# Align .got to 0x4000 if .data.rel.ro doesn't exist
	.got : ALIGN(8) {
		*(.got)
	}

	# Align .got.plt to 0x4000 if .got doesn't exist
	.got.plt : ALIGN(8) {
		*(.got.plt)
	}

	.data.sce_process_param : ALIGN(0x4000) {
		KEEP(*(.data.sce_process_param))
	}

	.data.sce_module_param : ALIGN(0x4000) {
		KEEP(*(.data.sce_module_param))
	}

	.data : {
		*(.data)
		# ficam na parte de gravar: o proprio plugin acerta os enderecos ao entrar (realocar() em base.c)
		*(.data.rel.ro .data.rel.ro.*)
	}

	.bss : {
		*(.bss .bss.*)
	}

	# Force .got.plt to appear, because SPRX requires a valid .got.plt.
	/DISCARD/ : {
		QUAD(_GLOBAL_OFFSET_TABLE_)
		*(.eh_frame)
		*(.eh_frame_hdr)
	}
}
