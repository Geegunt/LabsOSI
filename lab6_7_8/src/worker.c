#include "ipc.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zmq.h>

struct entry {
    char *key;
    int value;
    struct entry *next;
};

int dictionary(struct entry **entries, const struct packet *request, void *up)
{
    struct entry *entry = *entries;
    while (entry != NULL && strcmp(entry->key, request->data) != 0)
        entry = entry->next;
    if (request->flag) {
        if (entry == NULL) {
            entry = malloc(sizeof(*entry));
            if (entry == NULL)
                return send_packet(up, REPLY, request->sequence, request->target, 0, 3, "Не удалось выделить память");
            entry->key = strdup(request->data);
            if (entry->key == NULL) {
                free(entry);
                return send_packet(up, REPLY, request->sequence, request->target, 0, 3, "Не удалось выделить память");
            }
            entry->next = *entries;
            *entries = entry;
        }
        entry->value = request->value;
        return send_packet(up, REPLY, request->sequence, request->target, 0, 1, "");
    }
    return send_packet(up, REPLY, request->sequence, request->target,
                       entry == NULL ? 0 : entry->value, entry == NULL ? 2 : 0, request->data);
}

int main(int argc, char **argv)
{
    int id, owner;
    if (argc != 4 || integer(argv[1], &id) || integer(argv[2], &owner)) {
        fprintf(stderr, "Запуск: worker ID PID_УПРАВЛЯЮЩЕГО АДРЕС_РОДИТЕЛЯ\n");
        return 1;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("Не удалось настроить сигнал");
        return 1;
    }
    char address[128];
    endpoint(address, sizeof(address), owner, id);
    void *context = zmq_ctx_new();
    if (context == NULL) {
        perror("Не удалось создать контекст");
        return 1;
    }
    void *inbox = make_socket(context, ZMQ_PULL, address, 1);
    void *up = make_socket(context, ZMQ_PUSH, argv[3], 0);
    void *down = NULL;
    int result = inbox == NULL || up == NULL;
    struct entry *entries = NULL;
    fprintf(stderr, "Узел id=%d PID=%ld, родитель ОС PID=%ld\n", id, (long)getpid(), (long)getppid());
    if (!result)
        result = send_packet(up, REPLY, 0, id, (int)getpid(), 0, "");
    int running = !result;
    while (running) {
        zmq_pollitem_t item = {inbox, 0, ZMQ_POLLIN, 0};
        int ready = zmq_poll(&item, 1, -1);
        if (ready == -1 && errno == EINTR)
            continue;
        if (ready == -1) {
            perror("Не удалось дождаться команды");
            result = 1;
            break;
        }
        struct packet *request = receive_packet(inbox);
        if (request == NULL) {
            result = 1;
            break;
        }
        if (request->operation == REPLY) {
            result = send_packet(up, REPLY, request->sequence, request->target,
                                 request->value, request->flag, request->data);
        } else if (request->target != id) {
            if (down == NULL)
                result = send_packet(up, REPLY, request->sequence, request->target, 0, 3, "Node is unavailable");
            else if (send_packet(down, request->operation, request->sequence, request->target,
                                 request->value, request->flag, request->data))
                result = send_packet(up, REPLY, request->sequence, request->target, 0, 3, "Node is unavailable");
        } else if (request->operation == EXEC) {
            result = dictionary(&entries, request, up);
        } else if (request->operation == SET_CHILD || request->operation == SET_PARENT) {
            void **socket = request->operation == SET_CHILD ? &down : &up;
            void *replacement = *request->data ? make_socket(context, ZMQ_PUSH, request->data, 0) : NULL;
            if (*request->data && replacement == NULL) {
                result = send_packet(up, REPLY, request->sequence, id, 0, 3, "Не удалось подключиться");
            } else {
                result = close_socket(*socket);
                *socket = replacement;
                if (!result)
                    result = send_packet(up, REPLY, request->sequence, id, 0, 0, "");
            }
        } else {
            result = send_packet(up, REPLY, request->sequence, id, 0, 0, "");
            if (request->operation == STOP)
                running = 0;
        }
        free(request);
        if (result)
            running = 0;
    }
    while (entries != NULL) {
        struct entry *next = entries->next;
        free(entries->key);
        free(entries);
        entries = next;
    }
    result |= close_socket(down);
    result |= close_socket(up);
    result |= close_socket(inbox);
    if (zmq_ctx_term(context) == -1) {
        perror("Не удалось закрыть контекст");
        result = 1;
    }
    if (unlink(address + 6) == -1 && errno != ENOENT) {
        perror("Не удалось удалить сокет");
        result = 1;
    }
    return result;
}
