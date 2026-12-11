.386
.model flat, C
extern rf_timeout_original_handler:DWORD
.code
rf_timeout_handler PROC
    jmp DWORD PTR [rf_timeout_original_handler]
rf_timeout_handler ENDP
.safeseh rf_timeout_handler
END
