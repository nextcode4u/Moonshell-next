.section .rodata
.balign 4
.global msn_loader_start, msn_loader_end
msn_loader_start:
.incbin "build/homebrew-loader/load.bin"
.balign 4
msn_loader_end:
