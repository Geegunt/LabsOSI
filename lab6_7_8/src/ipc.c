#include "ipc.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zmq.h>

void endpoint(char *text, size_t size, pid_t owner, int id)
{
    snprintf(text, size, "ipc:///tmp/labsosi-%ld-%d.sock", (long)owner, id);
}

void *make_socket(void *context, int type, const char *address, int bind_socket)
{
    void *socket = zmq_socket(context, type);
    if (socket == NULL) {
        perror("Не удалось создать сокет ZeroMQ");
        return NULL;
    }
    int timeout = 500;
    if (zmq_setsockopt(socket, ZMQ_LINGER, &timeout, sizeof(timeout)) == -1 ||
        zmq_setsockopt(socket, ZMQ_SNDTIMEO, &timeout, sizeof(timeout)) == -1 ||
        zmq_setsockopt(socket, ZMQ_RCVTIMEO, &timeout, sizeof(timeout)) == -1 ||
        (bind_socket ? zmq_bind(socket, address) : zmq_connect(socket, address)) == -1) {
        perror("Не удалось настроить сокет ZeroMQ");
        if (zmq_close(socket) == -1)
            perror("Не удалось закрыть сокет");
        return NULL;
    }
    return socket;
}

int close_socket(void *socket)
{
    if (socket != NULL && zmq_close(socket) == -1) {
        perror("Не удалось закрыть сокет");
        return 1;
    }
    return 0;
}

int send_packet(void *socket, int operation, int sequence, int target,
                int value, int flag, const char *data)
{
    size_t size = sizeof(struct packet) + strlen(data) + 1;
    struct packet *packet = malloc(size);
    if (packet == NULL) {
        perror("Не удалось выделить память сообщения");
        return 1;
    }
    packet->operation = operation;
    packet->sequence = sequence;
    packet->target = target;
    packet->value = value;
    packet->flag = flag;
    strcpy(packet->data, data);
    int sent;
    do {
        sent = zmq_send(socket, packet, size, 0);
    } while (sent == -1 && errno == EINTR);
    free(packet);
    if (sent == -1) {
        perror("Не удалось отправить сообщение");
        return 1;
    }
    return 0;
}

struct packet *receive_packet(void *socket)
{
    zmq_msg_t message;
    if (zmq_msg_init(&message) == -1) {
        perror("Не удалось создать сообщение");
        return NULL;
    }
    int received;
    do {
        received = zmq_msg_recv(&message, socket, 0);
    } while (received == -1 && errno == EINTR);
    struct packet *packet = NULL;
    if (received >= 0) {
        size_t size = zmq_msg_size(&message);
        if (size >= sizeof(struct packet) + 1 &&
            ((char *)zmq_msg_data(&message))[size - 1] == '\0') {
            packet = malloc(size);
            if (packet != NULL)
                memcpy(packet, zmq_msg_data(&message), size);
            else
                perror("Не удалось выделить память ответа");
        } else {
            fprintf(stderr, "Повреждённое сообщение\n");
        }
    } else if (errno != EAGAIN) {
        perror("Не удалось получить сообщение");
    }
    if (zmq_msg_close(&message) == -1)
        perror("Не удалось освободить сообщение");
    return packet;
}

int integer(const char *text, int *value)
{
    if (text == NULL)
        return 1;
    char *end;
    errno = 0;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE || number < INT_MIN || number > INT_MAX)
        return 1;
    *value = (int)number;
    return 0;
}
