.386
.model flat, C
extern host_join_original_handler:DWORD
.code
host_join_handler PROC
    jmp DWORD PTR [host_join_original_handler]
host_join_handler ENDP
.safeseh host_join_handler
END
