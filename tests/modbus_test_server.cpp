// Modbus TCP server used by the integration test.
// Usage: modbus_test_server PORT LOGFILE
// Writes "ready" to LOGFILE once listening, then one line "index count" per request.
#include <modbus.h>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    modbus_t *ctx = modbus_new_tcp("127.0.0.1", atoi(argv[1]));
    // Registers 0..19 exist; 20..29 do not (illegal data address); 30..39 exist again.
    modbus_mapping_t *m = modbus_mapping_new_start_address(0, 0, 0, 0, 0, 40, 0, 0);
    if (!ctx || !m) return 1;
    m->tab_registers[0] = 0x1234;
    m->tab_registers[1] = 0x5678;
    m->tab_registers[2] = 0xFFFF;
    m->tab_registers[4] = 0x3FC0;
    m->tab_registers[5] = 0x0000;
    m->tab_registers[6] = 0xFFFF;
    m->tab_registers[7] = 0xFFFE;
    m->tab_registers[10] = 10;
    m->tab_registers[30] = 30;

    int s = modbus_tcp_listen(ctx, 5);
    if (s < 0) return 1;
    FILE *log = fopen(argv[2], "a");   // append: the test may truncate it
    if (!log) return 1;
    fprintf(log, "ready\n");
    fflush(log);

    for (;;) {
        if (modbus_tcp_accept(ctx, &s) < 0) continue;
        uint8_t q[MODBUS_TCP_MAX_ADU_LENGTH];
        for (;;) {
            int rc = modbus_receive(ctx, q);
            if (rc <= 0) break;
            int off = modbus_get_header_length(ctx);
            int index = q[off + 1] << 8 | q[off + 2];
            int count = q[off + 3] << 8 | q[off + 4];
            if (index + count > 20 && index < 30) {
                modbus_reply_exception(ctx, q, MODBUS_EXCEPTION_ILLEGAL_DATA_ADDRESS);
            } else {
                modbus_reply(ctx, q, rc, m);
            }
            fprintf(log, "%d %d\n", index, count);
            fflush(log);
        }
        modbus_close(ctx);
    }
}
