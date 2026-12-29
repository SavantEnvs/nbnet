/* Fuzz harness: the vendored sheredom json.h parser (net_drivers/json.h), used by the native
 * WebRTC driver (net_drivers/webrtc_c.h) to parse signalling messages from remote peers. */
#include <stdlib.h>
#include "../net_drivers/json.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct json_parse_result_s result;
    struct json_value_s *root = json_parse_ex(data, size, json_parse_flags_default, NULL, NULL, &result);
    free(root);
    return 0;
}
