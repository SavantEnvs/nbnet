/* nbnet requires the application to define its logging macros before including nbnet.h.
 * Fuzzing wants no output. */
#define NBN_LogInfo(...) ((void)0)
#define NBN_LogError(...) ((void)0)
#define NBN_LogDebug(...) ((void)0)
#define NBN_LogTrace(...) ((void)0)
#define NBN_LogWarning(...) ((void)0)
