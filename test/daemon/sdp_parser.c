// Keep the real SDP byte-event producer, while the daemon fixture mocks query
// scheduling and readiness instead of opening a Bluetooth connection.
#define sdp_client_ready unused_sdp_client_ready
#define sdp_client_query unused_sdp_client_query
#include "../../src/classic/sdp_client.c"
