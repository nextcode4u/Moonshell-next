.section .rodata
.balign 4
.global msn_loader_start, msn_loader_end
msn_loader_start:
.incbin "build/homebrew-loader/load.bin"
.balign 4
msn_loader_end:

.global msn_return_start, msn_return_end, msn_stub_start, msn_stub_end
msn_return_start:
.incbin "build/homebrew-loader/return.bin"
.balign 4
msn_return_end:
msn_stub_start:
.incbin "build/homebrew-loader/bootstub.bin"
.balign 4
msn_stub_end:
