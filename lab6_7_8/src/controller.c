#include "ipc.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <zmq.h>

struct node {
    int id;
    int parent;
    int child;
    pid_t pid;
    int active;
    void *socket;
};
struct pending {
    int sequence;
    int id;
    long long deadline;
    struct pending *next;
};
struct network {
    void *context;
    void *inbox;
    struct node *nodes;
    size_t count;
    int sequence;
    struct pending *pending;
    pid_t owner;
};
volatile sig_atomic_t stopped = 0;

void stop_controller(int signal_number)
{
    (void)signal_number;
    stopped = 1;
}

long long milliseconds(void)
{
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) == -1) {
        perror("Не удалось получить время");
        stopped = 1;
        return 0;
    }
    return (long long)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

int find_node(struct network *network, int id)
{
    for (size_t i = 0; i < network->count; ++i)
        if (network->nodes[i].active && network->nodes[i].id == id)
            return (int)i;
    return -1;
}

void *route(struct network *network, int index)
{
    while (index >= 0 && network->nodes[index].parent != -1)
        index = find_node(network, network->nodes[index].parent);
    return index < 0 ? NULL : network->nodes[index].socket;
}

void print_reply(struct network *network, struct packet *reply)
{
    struct pending **link = &network->pending;
    while (*link != NULL && (*link)->sequence != reply->sequence)
        link = &(*link)->next;
    if (*link == NULL)
        return;
    struct pending *pending = *link;
    if (reply->flag == 3)
        printf("Error:%d: %s\n", pending->id, reply->data);
    else if (reply->flag == 2)
        printf("Ok:%d: '%s' not found\n", pending->id, reply->data);
    else if (reply->flag == 1)
        printf("Ok:%d\n", pending->id);
    else
        printf("Ok:%d: %d\n", pending->id, reply->value);
    *link = pending->next;
    free(pending);
}

void expire_requests(struct network *network)
{
    long long now = milliseconds();
    struct pending **link = &network->pending;
    while (*link != NULL) {
        struct pending *pending = *link;
        if (pending->deadline <= now) {
            printf("Error:%d: Node is unavailable\n", pending->id);
            *link = pending->next;
            free(pending);
        } else {
            link = &pending->next;
        }
    }
    for (;;) {
        pid_t pid = waitpid(-1, NULL, WNOHANG);
        if (pid > 0) {
            for (size_t i = 0; i < network->count; ++i)
                if (network->nodes[i].pid == pid)
                    network->nodes[i].pid = 0;
        } else if (pid == -1 && errno == EINTR) {
            continue;
        } else {
            if (pid == -1 && errno != ECHILD) {
                perror("Не удалось проверить завершение узлов");
                stopped = 1;
            }
            break;
        }
    }
}

int next_sequence(struct network *network)
{
    if (network->sequence == INT_MAX) {
        fprintf(stderr, "Исчерпаны номера запросов\n");
        stopped = 1;
        return 0;
    }
    return ++network->sequence;
}

int await_reply(struct network *network, int sequence, int id)
{
    long long deadline = milliseconds() + 1200;
    while (!stopped && milliseconds() < deadline) {
        zmq_pollitem_t item = {network->inbox, 0, ZMQ_POLLIN, 0};
        int result = zmq_poll(&item, 1, 50);
        if (result == -1 && errno != EINTR) {
            perror("Не удалось дождаться ответа");
            return 1;
        }
        if (result > 0) {
            struct packet *reply = receive_packet(network->inbox);
            if (reply != NULL) {
                if (reply->sequence == sequence && reply->target == id) {
                    int failed = reply->flag == 3;
                    free(reply);
                    return failed;
                }
                print_reply(network, reply);
                free(reply);
            }
        }
        expire_requests(network);
    }
    return 1;
}

int request(struct network *network, int index, int operation, const char *data)
{
    int sequence = next_sequence(network);
    void *socket = route(network, index);
    if (socket == NULL || send_packet(socket, operation, sequence,
        network->nodes[index].id, 0, 0, data))
        return 1;
    return await_reply(network, sequence, network->nodes[index].id);
}

int create_node(struct network *network, int id, int parent)
{
    if (find_node(network, id) >= 0) {
        puts("Error: Already exists");
        return 0;
    }
    int parent_index = find_node(network, parent);
    if (parent != -1 && parent_index < 0) {
        puts("Error: Parent not found");
        return 0;
    }
    if (parent != -1 && request(network, parent_index, PING, "")) {
        puts("Error: Parent is unavailable");
        return 0;
    }
    if (parent_index >= 0 && network->nodes[parent_index].child != -1) {
        puts("Error: У родителя уже есть следующий узел списка");
        return 0;
    }
    struct node *nodes = realloc(network->nodes, (network->count + 1) * sizeof(*nodes));
    if (nodes == NULL) {
        perror("Не удалось расширить реестр узлов");
        return 1;
    }
    network->nodes = nodes;
    char parent_address[128], own_address[128];
    endpoint(parent_address, sizeof(parent_address), network->owner, parent);
    endpoint(own_address, sizeof(own_address), network->owner, id);
    void *socket = parent == -1 ? make_socket(network->context, ZMQ_PUSH, own_address, 0) : NULL;
    if (parent == -1 && socket == NULL)
        return 1;
    char id_text[32], owner_text[32];
    snprintf(id_text, sizeof(id_text), "%d", id);
    snprintf(owner_text, sizeof(owner_text), "%ld", (long)network->owner);
    pid_t pid = fork();
    if (pid == -1) {
        perror("Не удалось создать узел");
        close_socket(socket);
        return 1;
    }
    if (pid == 0) {
        execl("./worker", "worker", id_text, owner_text, parent_address, (char *)NULL);
        const char message[] = "Не удалось запустить узел\n";
        if (write(STDERR_FILENO, message, sizeof(message) - 1) == -1)
            _exit(1);
        _exit(1);
    }
    size_t index = network->count++;
    network->nodes[index] = (struct node){id, parent, -1, pid, 1, socket};
    int failed = await_reply(network, 0, id);
    if (!failed && parent_index >= 0)
        failed = request(network, parent_index, SET_CHILD, own_address);
    if (failed) {
        puts("Error: Не удалось подключить узел");
        network->nodes[index].active = 0;
        if (network->nodes[index].pid > 0 && kill(network->nodes[index].pid, SIGTERM) == -1 && errno != ESRCH)
            perror("Не удалось завершить узел");
        return 0;
    }
    if (parent_index >= 0)
        network->nodes[parent_index].child = id;
    printf("Ok: %ld\n", (long)pid);
    return 0;
}

int remove_node(struct network *network, int index)
{
    struct node *node = &network->nodes[index];
    if (request(network, index, PING, "")) {
        puts("Error: Node is unavailable");
        return 0;
    }
    int child_index = find_node(network, node->child);
    int parent_index = find_node(network, node->parent);
    char parent_address[128], child_address[128];
    endpoint(parent_address, sizeof(parent_address), network->owner, node->parent);
    if (child_index >= 0 && request(network, child_index, SET_PARENT, parent_address)) {
        puts("Error: Недоступен следующий узел списка");
        return 0;
    }
    void *new_root = NULL;
    if (child_index >= 0)
        endpoint(child_address, sizeof(child_address), network->owner, node->child);
    else
        child_address[0] = '\0';
    if (parent_index < 0 && child_index >= 0) {
        new_root = make_socket(network->context, ZMQ_PUSH, child_address, 0);
        if (new_root == NULL)
            return 1;
    }
    if (request(network, index, STOP, "")) {
        close_socket(new_root);
        puts("Error: Node is unavailable");
        return 0;
    }
    if (parent_index >= 0 && request(network, parent_index, SET_CHILD, child_address)) {
        close_socket(new_root);
        puts("Error: Parent is unavailable");
        return 0;
    }
    if (parent_index >= 0)
        network->nodes[parent_index].child = node->child;
    if (child_index >= 0) {
        network->nodes[child_index].parent = node->parent;
        if (parent_index < 0)
            network->nodes[child_index].socket = new_root;
    }
    if (node->pid > 0) {
        pid_t waited;
        do {
            waited = waitpid(node->pid, NULL, 0);
        } while (waited == -1 && errno == EINTR);
        if (waited == -1 && errno != ECHILD) {
            perror("Не удалось дождаться удалённого узла");
            return 1;
        }
        node->pid = 0;
    }
    node->active = 0;
    if (close_socket(node->socket))
        return 1;
    node->socket = NULL;
    puts("Ok");
    return 0;
}

int command(struct network *network, char *line)
{
    char *save;
    char *name = strtok_r(line, " \t\r\n", &save);
    if (name == NULL)
        return 0;
    if (strcmp(name, "pingall") == 0) {
        if (strtok_r(NULL, " \t\r\n", &save) != NULL) {
            puts("Error: Неверная команда");
            return 0;
        }
        size_t capacity = network->count ? network->count : 1;
        int *ids = malloc(capacity * sizeof(int));
        if (ids == NULL) {
            perror("Не удалось выделить память проверки");
            return 1;
        }
        size_t unavailable = 0;
        for (size_t i = 0; i < network->count; ++i)
            if (network->nodes[i].active && request(network, (int)i, PING, ""))
                ids[unavailable++] = network->nodes[i].id;
        printf("Ok: ");
        if (unavailable == 0)
            printf("-1");
        for (size_t i = 0; i < unavailable; ++i)
            printf("%s%d", i ? ";" : "", ids[i]);
        putchar('\n');
        free(ids);
        return 0;
    }
    if (strcmp(name, "exit") == 0) {
        stopped = 1;
        return 0;
    }
    int id;
    if (integer(strtok_r(NULL, " \t\r\n", &save), &id) || id < 0) {
        puts("Error: Неверный идентификатор");
        return 0;
    }
    if (strcmp(name, "create") == 0) {
        int parent;
        if (integer(strtok_r(NULL, " \t\r\n", &save), &parent) || parent < -1 ||
            strtok_r(NULL, " \t\r\n", &save) != NULL) {
            puts("Error: create ID PARENT, корень: PARENT=-1");
            return 0;
        }
        return create_node(network, id, parent);
    }
    int index = find_node(network, id);
    if (strcmp(name, "remove") == 0) {
        if (strtok_r(NULL, " \t\r\n", &save) != NULL)
            puts("Error: Неверная команда");
        else if (index < 0)
            puts("Error: Not found");
        else
            return remove_node(network, index);
        return 0;
    }
    if (strcmp(name, "exec") != 0) {
        puts("Error: Неизвестная команда");
        return 0;
    }
    if (index < 0) {
        printf("Error:%d: Not found\n", id);
        return 0;
    }
    char *key = strtok_r(NULL, " \t\r\n", &save);
    char *value_text = strtok_r(NULL, " \t\r\n", &save);
    int value = 0;
    int valid = key != NULL && *key != '\0';
    if (key != NULL)
        for (size_t i = 0; key[i]; ++i)
            if (!((key[i] >= 'A' && key[i] <= 'Z') || (key[i] >= 'a' && key[i] <= 'z') ||
                  (key[i] >= '0' && key[i] <= '9')))
                valid = 0;
    if (!valid || (value_text != NULL && integer(value_text, &value)) ||
        strtok_r(NULL, " \t\r\n", &save) != NULL) {
        printf("Error:%d: exec ID KEY [VALUE], ключ: A-Z a-z 0-9\n", id);
        return 0;
    }
    struct pending *pending = malloc(sizeof(*pending));
    if (pending == NULL) {
        perror("Не удалось выделить память запроса");
        return 1;
    }
    int sequence = next_sequence(network);
    void *socket = route(network, index);
    if (socket == NULL || send_packet(socket, EXEC, sequence, id, value, value_text != NULL, key)) {
        free(pending);
        printf("Error:%d: Node is unavailable\n", id);
        return 0;
    }
    *pending = (struct pending){sequence, id, milliseconds() + 1500, network->pending};
    network->pending = pending;
    return 0;
}

int cleanup(struct network *network)
{
    int result = 0;
    for (size_t i = 0; i < network->count; ++i)
        if (network->nodes[i].pid > 0 && kill(network->nodes[i].pid, SIGTERM) == -1 && errno != ESRCH) {
            perror("Не удалось завершить узел");
            result = 1;
        }
    for (;;) {
        pid_t pid = waitpid(-1, NULL, 0);
        if (pid > 0 || (pid == -1 && errno == EINTR))
            continue;
        if (pid == -1 && errno != ECHILD) {
            perror("Не удалось дождаться узлов");
            result = 1;
        }
        break;
    }
    for (size_t i = 0; i < network->count; ++i) {
        result |= close_socket(network->nodes[i].socket);
        char address[128];
        endpoint(address, sizeof(address), network->owner, network->nodes[i].id);
        if (unlink(address + 6) == -1 && errno != ENOENT) {
            perror("Не удалось удалить сокет узла");
            result = 1;
        }
    }
    while (network->pending != NULL) {
        struct pending *next = network->pending->next;
        free(network->pending);
        network->pending = next;
    }
    free(network->nodes);
    result |= close_socket(network->inbox);
    if (zmq_ctx_term(network->context) == -1) {
        perror("Не удалось закрыть контекст");
        result = 1;
    }
    char address[128];
    endpoint(address, sizeof(address), network->owner, -1);
    if (unlink(address + 6) == -1 && errno != ENOENT) {
        perror("Не удалось удалить управляющий сокет");
        result = 1;
    }
    return result;
}

int main(void)
{
    if (signal(SIGINT, stop_controller) == SIG_ERR || signal(SIGTERM, stop_controller) == SIG_ERR ||
        signal(SIGPIPE, SIG_IGN) == SIG_ERR || setvbuf(stdin, NULL, _IONBF, 0) != 0) {
        perror("Не удалось настроить управляющий процесс");
        return 1;
    }
    struct network network = {0};
    network.owner = getpid();
    network.context = zmq_ctx_new();
    if (network.context == NULL) {
        perror("Не удалось создать контекст");
        return 1;
    }
    char address[128];
    endpoint(address, sizeof(address), network.owner, -1);
    network.inbox = make_socket(network.context, ZMQ_PULL, address, 1);
    if (network.inbox == NULL)
        return cleanup(&network) | 1;
    fprintf(stderr, "Управляющий PID=%ld\n", (long)network.owner);
    char *line = NULL;
    size_t capacity = 0;
    int input = 1, result = 0;
    while (!stopped && (input || network.pending != NULL)) {
        zmq_pollitem_t items[] = {{network.inbox, 0, ZMQ_POLLIN, 0},
                                 {NULL, STDIN_FILENO, input ? ZMQ_POLLIN : 0, 0}};
        int ready = zmq_poll(items, 2, 50);
        if (ready == -1 && errno != EINTR) {
            perror("Ошибка ожидания событий");
            result = 1;
            break;
        }
        if (items[0].revents & ZMQ_POLLIN) {
            struct packet *reply = receive_packet(network.inbox);
            if (reply != NULL) {
                print_reply(&network, reply);
                free(reply);
            }
        }
        if (input && (items[1].revents & (ZMQ_POLLIN | ZMQ_POLLERR))) {
            if (getline(&line, &capacity, stdin) == -1) {
                if (!feof(stdin)) {
                    perror("Не удалось прочитать команду");
                    result = 1;
                }
                input = 0;
            } else if (command(&network, line)) {
                result = 1;
                break;
            }
        }
        expire_requests(&network);
        if (ferror(stdout) || fflush(stdout) == EOF) {
            perror("Не удалось вывести ответ");
            result = 1;
            break;
        }
    }
    free(line);
    return cleanup(&network) | result;
}
