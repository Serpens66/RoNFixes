.386
.model flat, C
extern cache_original_handler:DWORD
.code
cache_handler PROC
    jmp DWORD PTR [cache_original_handler]
cache_handler ENDP
.safeseh cache_handler
END
