#include "syscall.h"
#include "lib.h"


#define MAX_LINE_SIZE  60
#define MAX_ARG_COUNT  32
#define ARG_SEPARATOR  ' '

#define NULL  ((void *) 0)


static inline void
WritePrompt(OpenFileId output)
{
    static const char PROMPT[] = "$ ";
    Write(PROMPT, sizeof PROMPT - 1, output);
}

static inline void
WriteError(const char *description, OpenFileId output)
{
    // TODO: how to make sure that `description` is not `NULL`?

    static const char PREFIX[] = "Error: ";
    static const char SUFFIX[] = "\n";

    Write(PREFIX, sizeof PREFIX - 1, output);
    Write(description, strlen(description), output);
    Write(SUFFIX, sizeof SUFFIX - 1, output);
}

static unsigned
ReadLine(char *buffer, unsigned size, OpenFileId input)
{
    // TODO: how to make sure that `buffer` is not `NULL`?

    unsigned i;

    for (i = 0; i < size; i++) {
        Read(&buffer[i], 1, input);
        // TODO: what happens when the input ends?
        if (buffer[i] == '\n') {
            buffer[i] = '\0';
            break;
        }
    }
    return i;
}

static int
PrepareArguments(char *line, char **argv, unsigned argvSize)
{
    // TODO: how to make sure that `line` and `argv` are not `NULL`?, and
    //       for `argvSize`, what precondition should be fulfilled?
    //
    // TODO: use `bool` instead of `int` as return type; for doing this,
    //       given that we are in C and not C++, it is convenient to include
    //       `stdbool.h`.

    unsigned argCount;

    argv[0] = line;
    argCount = 1;

    // Traverse the whole line and replace spaces between arguments by null
    // characters, so as to be able to treat each argument as a standalone
    // string.
    //
    // TODO: what happens if there are two consecutive spaces?, and what
    //       about spaces at the beginning of the line?, and at the end?
    //
    // TODO: what if the user wants to include a space as part of an
    //       argument?
    for (unsigned i = 0; line[i] != '\0'; i++) {
        if (line[i] == ARG_SEPARATOR) {
            if (argCount == argvSize - 1) {
                // The maximum of allowed arguments is exceeded, and
                // therefore the size of `argv` is too.  Note that 1 is
                // decreased in order to leave space for the NULL at the end.
                return 0;
            }
            line[i] = '\0';
            argv[argCount] = &line[i + 1];
            argCount++;
        }
    }

    argv[argCount] = NULL;
    return 1;
}

int
main(void)
{
    const OpenFileId INPUT  = CONSOLE_INPUT;
    const OpenFileId OUTPUT = CONSOLE_OUTPUT;
    char             line[MAX_LINE_SIZE];
    char            *argv[MAX_ARG_COUNT];
    char            cwd[256];

    for (;;) {
        if (GetCwd(cwd, sizeof(cwd)) < 0) {
            puts("[error al obtener cwd]");
        }
        Write(cwd, strlen(cwd), OUTPUT);
        WritePrompt(OUTPUT);
        const unsigned lineSize = ReadLine(line, MAX_LINE_SIZE, INPUT);
        if (lineSize == 0) {
            continue;
        }

        int parallel = 0;

        if (line[0] == '&') parallel = 1;

        if (PrepareArguments((parallel) ? line + 1 : line, argv, MAX_ARG_COUNT) == 0) {
            WriteError("too many arguments.", OUTPUT);
            continue;
        }

        int line_length = strlen(line);

        if (line_length > 1 && line[0] == 'c' && line[1] == 'd') {
            if (Chdir(argv[1]) < 0) {
                puts("ruta invalida");
            }
            continue;
        }

        if (line_length > 1 && line[0] == 'l' && line[1] == 's') {
            Ls((argv[1]) ? argv[1] : "");
            continue;
        }

        if (line_length > 1 && line[0] == 'r' && line[1] == 'm') {
            int i = 1;
            while (argv[i] && i < MAX_ARG_COUNT) {

                if (Remove(argv[i]) < 0) {
                    puts("no existe el archivo: ");
                    puts(argv[i]);
                }
                i++;

            }
            continue;
        }

        if (line_length > 4 && line[0] == 'm' && line[1] == 'k' && line[2] == 'd' && line[3] == 'i' && line[4] == 'r') {
            int i = 1;
            while (argv[i] && i < MAX_ARG_COUNT) {

                if (Mkdir(argv[i]) < 0) {
                    puts("no se se pudo crear el directorio: ");
                    puts(argv[i]);
                }
                i++;

            }
            continue;
        }

        if (line_length > 3 && line[0] == 'e' && line[1] == 'x' && line[2] == 'i' && line[3] == 't') {
            Exit(0);
            continue;
        }

        // Comment and uncomment according to whether command line arguments
        // are given in the system call or not.
        //const SpaceId newProc = Exec(line);
        const SpaceId newProc = Exec2((parallel) ? line + 1 : line, argv);

        // TODO: check for errors when calling `Exec`; this depends on how
        //       errors are reported.

        if (newProc < 0) {
            puts("comando invalido");
            continue;
        }

        int status = 0;

        if (!parallel) {
            status = Join(newProc);
            char salida[64];
            itoa(status, salida);
            puts("salida del programa:");
            puts(salida);

        }

        parallel = 0;

        // TODO: is it necessary to check for errors after `Join` too, or
        //       can you be sure that, with the implementation of the system
        //       call handler you made, it will never give an error?; what
        //       happens if tomorrow the implementation changes and new
        //       error conditions appear?
    }

    // Never reached.
    return -1;
}
