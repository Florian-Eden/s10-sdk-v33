#pragma once

// Optional local Linux build-session API. Use the workspace root as the
// current directory and a single calling thread. Keep the C numeric locale.
// Only edit s10_gains.def between requests. On STALE, close the session
// and run a new workspace build before reopening. No runtime hot reload.
#ifdef __cplusplus
extern "C" {
#endif

typedef struct S10Session S10Session;
enum { S10_OK = 0, S10_ERROR = 1, S10_STALE = 3 };
// sdk_open monitors SDK inputs only. workspace_open also monitors other
// language bindings, the install tree, and the full workspace graph.
// Both return NULL if the freshly built snapshot cannot be verified.
S10Session* s10_sdk_open(void);
S10Session* s10_workspace_open(void);
int s10_sdk_update(S10Session* session);
void s10_sdk_close(S10Session* session);

#ifdef __cplusplus
}
#endif
