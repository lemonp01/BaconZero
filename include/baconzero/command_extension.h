#pragma once
#include "baconzero/common.h"
#include "baconzero/device.h"
/* Callback tables borrow context; keep it alive at a stable address.
 * Required callbacks and object/output pointers must be non-NULL.
 * Operations run synchronously on one owner task; buffers are not retained. */
typedef enum { ExtensionResult_not_handled, ExtensionResult_ok, ExtensionResult_error } ExtensionResult;

typedef struct {
 void *context;
 ExtensionResult (*execute)(void*,size_t,const char *const*,Device*,Output*);
 void (*help)(void*,Output*);
} CommandExtension;
