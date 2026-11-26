#ifndef COMMANDS_H
#define COMMANDS_H

struct library {
    float (*integral)(float, float, float);
    float (*pi)(int);
};

int execute(const char *line, struct library functions);

#endif
