#ifndef IPC_H
#define IPC_H
#include <stddef.h>
#include <sys/types.h>
#define PING 1
#define EXEC 2
#define STOP 3
#define SET_CHILD 4
#define SET_PARENT 5
#define REPLY 6
struct packet {
    int operation;
    int sequence;
    int target;
    int value;
    int flag;
    char data[];
};
void endpoint(char *text, size_t size, pid_t owner, int id);
void *make_socket(void *context, int type, const char *address, int bind_socket);
int close_socket(void *socket);
int send_packet(void *socket, int operation, int sequence, int target,
                int value, int flag, const char *data);
struct packet *receive_packet(void *socket);
int integer(const char *text, int *value);
#endif
