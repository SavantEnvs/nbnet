/* Developer tool (not part of the build): writes valid starter packets for fuzz_server.
 * cc -I. mayhem/tools/gen_seeds.c -lm -o /tmp/gen_seeds && /tmp/gen_seeds mayhem/fuzz_server/testsuite */
#define NBNET_IMPL
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../nbnet_quiet.h"
#include "../../nbnet.h"

typedef struct { unsigned int length; uint8_t data[64]; } AppMsg;
static int AppMsg_Serialize(AppMsg *m, NBN_Stream *s)
{
    NBN_SerializeUInt(s, m->length, 0, 64);
    NBN_SerializeBytes(s, m->data, m->length);
    return 0;
}

static int n;
static const char *dir;

static void emit(NBN_Packet *p)
{
    NBN_Packet_Seal(p, NULL);
    char path[512];
    snprintf(path, sizeof path, "%s/seed%d.bin", dir, n++);
    FILE *f = fopen(path, "wb");
    fwrite(p->buffer, 1, p->size, f);
    fclose(f);
}

int main(int argc, char **argv)
{
    (void)argc;
    dir = argv[1];
    uint32_t pid = Endpoint_BuildProtocolId("fuzz");
    NBN_Packet p;

    /* connection request, on the reserved library channel */
    NBN_ConnectionRequestMessage req = {.length = 3, .data = {1, 2, 3}};
    NBN_Message m1 = {.header = {.id = 0, .type = NBN_CONNECTION_REQUEST_MESSAGE_TYPE, .channel_id = NBN_CHANNEL_RESERVED_LIBRARY_MESSAGES}, .data = &req};
    NBN_Packet_InitWrite(&p, pid, 1, 0, 0);
    NBN_Packet_WriteMessage(&p, &m1, (NBN_MessageSerializer)NBN_ConnectionRequestMessage_Serialize);
    emit(&p);

    /* application message on the unreliable channel */
    AppMsg am = {.length = 5, .data = "hello"};
    NBN_Message m2 = {.header = {.id = 0, .type = 0, .channel_id = NBN_CHANNEL_RESERVED_UNRELIABLE}, .data = &am};
    NBN_Packet_InitWrite(&p, pid, 2, 1, 0xffffffff);
    NBN_Packet_WriteMessage(&p, &m2, (NBN_MessageSerializer)AppMsg_Serialize);
    emit(&p);

    /* application message on the reliable channel */
    NBN_Message m3 = {.header = {.id = 0, .type = 0, .channel_id = NBN_CHANNEL_RESERVED_RELIABLE}, .data = &am};
    NBN_Packet_InitWrite(&p, pid, 3, 0, 0);
    NBN_Packet_WriteMessage(&p, &m3, (NBN_MessageSerializer)AppMsg_Serialize);
    emit(&p);

    /* connection request followed by an app message, in one packet */
    NBN_Packet_InitWrite(&p, pid, 4, 0, 0);
    NBN_Packet_WriteMessage(&p, &m1, (NBN_MessageSerializer)NBN_ConnectionRequestMessage_Serialize);
    m3.header.id = 1;
    NBN_Packet_WriteMessage(&p, &m3, (NBN_MessageSerializer)AppMsg_Serialize);
    emit(&p);

    /* a message chunk */
    NBN_MessageChunk ch = {.id = 0, .total = 2};
    memset(ch.data, 'A', 16);
    NBN_Message m4 = {.header = {.id = 0, .type = NBN_MESSAGE_CHUNK_TYPE, .channel_id = NBN_CHANNEL_RESERVED_RELIABLE}, .data = &ch};
    NBN_Packet_InitWrite(&p, pid, 5, 0, 0);
    NBN_Packet_WriteMessage(&p, &m4, (NBN_MessageSerializer)NBN_MessageChunk_Serialize);
    emit(&p);

    /* a bare header, no messages */
    NBN_Packet_InitWrite(&p, pid, 6, 0, 0);
    emit(&p);
    return 0;
}
