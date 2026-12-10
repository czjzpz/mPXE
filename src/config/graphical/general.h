/* The C renderer supports the x86 GOP and VESA backends. */
#if ( defined ( PLATFORM_efi ) && defined ( __x86_64__ ) ) || \
    ( defined ( PLATFORM_pcbios ) && \
      ( defined ( __i386__ ) || defined ( __x86_64__ ) ) )
#define GFX_UI
#define CONSOLE_CMD
#endif
