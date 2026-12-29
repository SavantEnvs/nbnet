/* Fuzz harness: raw UDP-style packets delivered to an nbnet game server.
 *
 * A stub in-memory driver replaces the socket driver (net_drivers/udp.h). Each input is one
 * datagram from one client, handled exactly as the UDP driver does it
 * (net_drivers/udp.h, serv_recv_packets): protocol-id check, NBN_Packet_InitRead,
 * NBN_DRIVER_SERV_CLIENT_CONNECTED for a new client, NBN_DRIVER_SERV_CLIENT_PACKET_RECEIVED.
 * Then the server is polled and the application accepts the connection / consumes messages. */
#define NBNET_IMPL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nbnet_quiet.h"
#include "../nbnet.h"

#define PROTOCOL_NAME "fuzz"
#define MSG_TYPE 0
#define MAX_DATA 64

typedef struct { unsigned int length; uint8_t data[MAX_DATA]; } AppMsg;

static AppMsg *AppMsg_Create(void) { return calloc(1, sizeof(AppMsg)); }
static void AppMsg_Destroy(AppMsg *m) { free(m); }
static int AppMsg_Serialize(AppMsg *m, NBN_Stream *s)
{
    NBN_SerializeUInt(s, m->length, 0, MAX_DATA);
    NBN_SerializeBytes(s, m->data, m->length);
    return 0;
}

static int StubStart(uint32_t protocol_id, uint16_t port) { (void)protocol_id; (void)port; return 0; }
static void StubStop(void) {}
static int StubRecv(void) { return 0; }
static int StubSendTo(NBN_Packet *p, NBN_Connection *c) { (void)p; (void)c; return 0; }
static void StubRemove(NBN_Connection *c) { (void)c; }
static int StubCliStart(uint32_t a, const char *b, uint16_t c) { (void)a; (void)b; (void)c; return 0; }
static int StubCliSend(NBN_Packet *p) { (void)p; return 0; }

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    NBN_Driver_Register(0, "fuzz", (NBN_DriverImplementation){
        .cli_start = StubCliStart, .cli_stop = StubStop, .cli_recv_packets = StubRecv,
        .cli_send_packet = StubCliSend,
        .serv_start = StubStart, .serv_stop = StubStop, .serv_recv_packets = StubRecv,
        .serv_send_packet_to = StubSendTo, .serv_remove_connection = StubRemove});
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* NBN_Packet_ReadProtocolId/InitRead take a full-size buffer; a datagram is at most
     * NBN_PACKET_MAX_SIZE bytes and the header must be complete (udp.h: bytes <= buffer size,
     * ReadProtocolId returns 0 below NBN_PACKET_HEADER_SIZE). */
    if (size < NBN_PACKET_HEADER_SIZE || size > NBN_PACKET_MAX_SIZE)
        return -1;

    uint8_t buffer[NBN_PACKET_MAX_SIZE];
    memcpy(buffer, data, size);

    /* fresh server per input: every input's result depends on that input alone */
    if (NBN_GameServer_StartEx(PROTOCOL_NAME, 4242) < 0)
        abort();
    NBN_GameServer_RegisterMessage(MSG_TYPE, (NBN_MessageBuilder)AppMsg_Create,
            (NBN_MessageDestructor)AppMsg_Destroy, (NBN_MessageSerializer)AppMsg_Serialize);

    uint32_t protocol_id = Endpoint_BuildProtocolId(PROTOCOL_NAME);

    /* the UDP driver drops datagrams of another protocol before they reach the core */
    if (NBN_Packet_ReadProtocolId(buffer, size) != protocol_id) {
        NBN_GameServer_Stop();
        return -1;
    }

    NBN_Connection *conn = NBN_GameServer_CreateClientConnection(0, NULL, protocol_id, 1);
    if (conn && NBN_Driver_RaiseEvent(NBN_DRIVER_SERV_CLIENT_CONNECTED, conn) == 0) {
        NBN_Packet packet;
        if (NBN_Packet_InitRead(&packet, conn, buffer, size) == 0)
            NBN_Driver_RaiseEvent(NBN_DRIVER_SERV_CLIENT_PACKET_RECEIVED, &packet);
    }

    int ev;
    for (int i = 0; i < 64 && (ev = NBN_GameServer_Poll()) != NBN_NO_EVENT; i++) {
        if (ev < 0)
            break;
        if (ev == NBN_NEW_CONNECTION) {
            NBN_GameServer_AcceptIncomingConnection();
        } else if (ev == NBN_CLIENT_MESSAGE_RECEIVED) {
            NBN_MessageInfo info = NBN_GameServer_GetMessageInfo();
            if (info.type == MSG_TYPE)
                AppMsg_Destroy((AppMsg *)info.data);
        }
    }
    NBN_GameServer_SendPackets();
    NBN_GameServer_Stop();
    return 0;
}
