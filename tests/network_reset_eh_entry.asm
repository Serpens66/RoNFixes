.386
.model flat,C
extern rf_network_reset_handler_target:DWORD
.code
rf_network_reset_handler PROC
 jmp DWORD PTR [rf_network_reset_handler_target]
rf_network_reset_handler ENDP
.safeseh rf_network_reset_handler
END
