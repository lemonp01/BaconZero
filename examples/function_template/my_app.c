#include "my_app.h"
#include <stdio.h>
#include <string.h>

static ExtensionResult execute(void *context, size_t argc,
                               const char *const *argv, Device *device, Output *out)
{
    MyApp *state = context;
    if (!argc || strcmp(argv[0], "myapp")) return ExtensionResult_not_handled;
    if (argc != 1) {
        output_write(out, "ERROR usage: myapp\n");
        return ExtensionResult_error;
    }

    /* Replace this operation with your feature. Validate arguments first. */
    ++state->calls;
    char text[80];
    snprintf(text, sizeof(text), "My app call %u; uptime %llu ms\n",
             state->calls, (unsigned long long)device_uptime_ms(device));
    output_write(out, text);
    return ExtensionResult_ok;
}

static void help(void *context, Output *out)
{
    (void)context;
    output_write(out, "  myapp - C function template\n");
}

CommandExtension my_app_init(MyApp *state)
{
    *state = (MyApp){0};
    return (CommandExtension){state, execute, help};
}
