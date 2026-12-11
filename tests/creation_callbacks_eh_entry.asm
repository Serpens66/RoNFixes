.386
.model flat,C
extern rf_creation_copy_handler_target:DWORD
extern rf_creation_invoke_handler_target:DWORD
.code
rf_creation_copy_handler PROC
 jmp DWORD PTR [rf_creation_copy_handler_target]
rf_creation_copy_handler ENDP
.safeseh rf_creation_copy_handler
rf_creation_invoke_handler PROC
 jmp DWORD PTR [rf_creation_invoke_handler_target]
rf_creation_invoke_handler ENDP
.safeseh rf_creation_invoke_handler
END
