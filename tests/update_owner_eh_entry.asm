.386
.model flat, C
extern rf_update_owner_original_handler:DWORD
.code
rf_update_owner_handler PROC
    jmp DWORD PTR [rf_update_owner_original_handler]
rf_update_owner_handler ENDP
.safeseh rf_update_owner_handler
END
