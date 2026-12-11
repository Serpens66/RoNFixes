.386
.model flat, C
extern callback_update_original_handler:DWORD
.code
callback_update_handler PROC
 jmp DWORD PTR [callback_update_original_handler]
callback_update_handler ENDP
.safeseh callback_update_handler
END
