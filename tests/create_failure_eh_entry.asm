.386
.model flat,C
extern rf_create_test_original_handler:DWORD
.code
rf_create_test_handler PROC
 jmp DWORD PTR [rf_create_test_original_handler]
rf_create_test_handler ENDP
.safeseh rf_create_test_handler
END
