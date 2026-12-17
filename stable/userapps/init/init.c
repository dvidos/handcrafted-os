#include <hcos/syslog.h>
#include <hcos/misc.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>

// Forward declaration for fatal, as it uses syslog_critical
void fatal(char *msg);


#define MAX_ARGS 16


typedef enum {
    CMD_TYPE_WAIT = 1,
    CMD_TYPE_ONCE,
    CMD_TYPE_REPEAT
} cmd_type_t;

typedef enum {
    ENV_TYPE_TEXT = 1,
    ENV_TYPE_GUI,
    ENV_TYPE_ANY
} env_type_t;


typedef struct {
    cmd_type_t type;
    env_type_t env;
    char *argv[MAX_ARGS + 1]; // +1 for NULL terminator
    int argc;
    pid_t pid; // Process ID if spawned
    bool active; // Is this command currently running or waiting to be respawned
    bool spawned_once; // Flag to track if 'once' commands have been spawned
} cmd_entry_t;

typedef struct cmd_list_node {
    cmd_entry_t *command;
    struct cmd_list_node *next;
} cmd_list_node_t;

typedef struct {
    cmd_list_node_t *head;
    int count;
} cmd_list_t;

// ---------------------------------------------------------

cmd_entry_t * cmd_create() {
    cmd_entry_t *cmd = (cmd_entry_t *)malloc(sizeof(cmd_entry_t));
    if (!cmd) {
        syslog_critical("Failed to allocate cmd_entry_t");
        return NULL;
    }
    memset(cmd, 0, sizeof(cmd_entry_t));
    cmd->type = CMD_TYPE_WAIT; // default type
    cmd->env = ENV_TYPE_ANY;   // default both
    cmd->pid = 0;
    cmd->active = false;
    cmd->spawned_once = false;

    return cmd;
}

void cmd_destroy(cmd_entry_t *cmd) {
    if (!cmd) return;
    for (int i = 0; i < cmd->argc; i++) {
        free(cmd->argv[i]);
    }
    free(cmd);
}

// Initialize command list
void cmd_list_init(cmd_list_t *list) {
    list->head = NULL;
    list->count = 0;
}

// Add a command to the list (takes ownership of cmd pointer)
void cmd_list_add(cmd_list_t *list, cmd_entry_t *cmd) {
    cmd_list_node_t *new_node = (cmd_list_node_t *)malloc(sizeof(cmd_list_node_t));
    if (!new_node) syslog_critical("Failed to allocate cmd_list_node_t");
    new_node->command = cmd;

    if (list->head == NULL) {
        list->head = new_node;
    } else {
        cmd_list_node_t *p = list->head;
        while (p->next != NULL)
            p = p->next;
        p->next = new_node;
    }
    new_node->next = NULL;
    list->count++;
}

// Destroy command list and its contents
void cmd_list_destroy(cmd_list_t *list) {
    cmd_list_node_t *current = list->head;
    while (current) {
        cmd_list_node_t *next = current->next;
        cmd_destroy(current->command);
        free(current);
        current = next;
    }
    list->head = NULL;
    list->count = 0;
}

void cmd_debug(const char *prefix, cmd_entry_t *cmd) {
    int size = 1024;
    char *line = malloc(size);
    if (line == NULL) return;

    strcpy(line, prefix);

    switch (cmd->env) {
        case ENV_TYPE_GUI:  strcat(line, "GUI "); break;
        case ENV_TYPE_TEXT: strcat(line, "TEXT"); break;
        case ENV_TYPE_ANY:  strcat(line, "ANY "); break;
        default:            strcat(line, "?   "); break;
    }
    strcat(line, "  ");

    switch (cmd->type) {
        case CMD_TYPE_ONCE:   strcat(line, "ONCE  "); break;
        case CMD_TYPE_REPEAT: strcat(line, "REPEAT"); break;
        case CMD_TYPE_WAIT:   strcat(line, "WAIT  "); break;
        default:              strcat(line, "?     "); break;
    }
    strcat(line, "  ");

    for (int i = 0; i < cmd->argc; i++) {
        strcat(line, "[");
        strcat(line, cmd->argv[i]);
        strcat(line, "]  ");
    }

    syslog_debug("%s", line);
    free(line);
}

void cmd_list_debug(cmd_list_t *list) {
    syslog_debug("Commands list");
    cmd_list_node_t *current = list->head;
    while (current) {
        cmd_debug("- ", current->command);
        current = current->next;
    }
}

// -----------------------------------------------------------------------

static bool parse_is_finished(char *ptr) {
    return (ptr == NULL) || (*ptr == '\0');
}

static void parse_skip_to_end(char **ptr) {
    char *start = *ptr;
    while (*start != '\0')
        start++;
    *ptr = start;
}

static void parse_skip_whitespace(char **ptr) {
    char *start = *ptr;
    while (*start == ' ' || *start == '\t')
        start++;
    *ptr = start;
}

static bool parse_is_comment(char **ptr) {
    return **ptr == '#';
}

static bool parse_get_keyword(char **curr_ptr, char *out, size_t out_size) {
    if (curr_ptr == NULL || *curr_ptr == NULL || out == NULL || out_size == 0)
        return false;

    char *p = *curr_ptr;

    while (*p == ' ' || *p == '\t')
        p++;

    if (*p == '\0' || *p == '#' || *p == '\n') {
        out[0] = '\0';
        *curr_ptr = p;
        return false; // end of line or comment
    }

    size_t out_len = 0;
    if (*p == '\'' || *p == '"') {
        char quote = *p++;
        while (*p != '\0' && *p != quote) {
            if (out_len + 1 < out_size)
                out[out_len++] = *p;
            p++;
        }
        if (*p != quote) {
            out[0] = '\0';
            *curr_ptr = NULL;
            return false; // unbalanced quote
        }
        p++; // consume closing quote

    } else {
        
        // anything but whitespace, end, comment
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\n' && *p != '#') {
            if (out_len + 1 < out_size)
                out[out_len++] = *p;
            p++;
        }
    }

    out[out_len] = '\0';
    *curr_ptr = p;
    return true;
}

static bool parse_accept_keyword(const char *keyword, char **curr_ptr) {
    char buffer[64];
    char *tmp = *curr_ptr;

    if (!parse_get_keyword(&tmp, buffer, sizeof(buffer)))
        return false;

    if (strcmp(buffer, keyword) != 0)
        return false;
    
    *curr_ptr = tmp;
    return true;
}




// Parses a single command line string into a cmd_entry_t structure
// Returns a dynamically allocated cmd_entry_t* or NULL on error/empty line
cmd_entry_t *parse_initrc_line(int line_no, char *line) {

    cmd_entry_t *cmd = cmd_create();
    char buffer[64];

    char *ptr = line;
    // syslog_debug("line[%d]: [%s]", line_no, line);

    parse_skip_whitespace(&ptr);
    while (!parse_is_finished(ptr)) {
        
        parse_skip_whitespace(&ptr);
        if (parse_is_comment(&ptr)) {
            break;  // no reason to continue parsing the line
        }

        // check for prefixes
        if (parse_accept_keyword("gui", &ptr)) {
            cmd->env = ENV_TYPE_GUI;
            continue;
        }
        if (parse_accept_keyword("text", &ptr)) {
            cmd->env = ENV_TYPE_TEXT;
            continue;
        }
        if (parse_accept_keyword("repeat", &ptr)) {
            cmd->type = CMD_TYPE_REPEAT;
            continue;
        }
        if (parse_accept_keyword("once", &ptr)) {
            cmd->type = CMD_TYPE_ONCE;
            continue;
        }
        if (parse_accept_keyword("wait", &ptr)) {
            cmd->type = CMD_TYPE_WAIT;
            continue;
        }

        // no more prefixes, this is command or arguments
        if (cmd->argc >= MAX_ARGS) {
            syslog_warn("Too many arguments in line %d, ignoring args %d plus", line_no, cmd->argc);
            break;
        }
        if (parse_get_keyword(&ptr, buffer, sizeof(buffer))) {
            cmd->argv[cmd->argc] = strdup(buffer);
            cmd->argc++;
            continue;
        }
    }
    
    // no arguments found means no valid command
    if (cmd->argc == 0) {
        cmd_destroy(cmd);
        return NULL;
    }
    return cmd;
}


void fatal(char *msg) {
    syslog_critical(msg);
    for(;;);
}

char *load_initrc_file() {
    int h = open("/etc/initrc", 0);
    if (h < 0) return NULL;

    int length = lseek(h, 0, SEEK_END);

    char *buff = malloc(length + 1);
    if (buff == NULL) fatal("Could not allocate buffer for initrc");
    memset(buff, 0, length + 1);

    lseek(h, 0, SEEK_SET);
    read(h, buff, length);
    close(h);
    
    return buff;
}

cmd_list_t *load_and_parse_initrc_commands() {
    char *text = load_initrc_file();
    if (text == NULL) {
        syslog_info("Error loading /etc/initrc file");
        return NULL;
    }

    cmd_list_t *commands = (cmd_list_t *)malloc(sizeof(cmd_list_t));
    if (!commands) {
        syslog_critical("Failed to allocate cmd_list_t");
        free(text);
        return NULL;
    }
    cmd_list_init(commands);

    char *start = text;
    char *saveptr_line;
    char *line = strtok_r(start, "\n", &saveptr_line);
    int line_no = 1;

    while (line != NULL) {
        cmd_entry_t *cmd = parse_initrc_line(line_no, line);
        if (cmd != NULL) {
            cmd_list_add(commands, cmd);
        }
        line = strtok_r(NULL, "\n", &saveptr_line);
        line_no++;
    }

    free(text); // Free the buffer loaded from initrc file
    return commands;
}

bool cmd_can_run(cmd_entry_t *cmd, bool is_gui) {
    if (cmd->env == ENV_TYPE_GUI && !is_gui)
        return false;
    if (cmd->env == ENV_TYPE_TEXT && is_gui)
        return false;
    
    return true;
}


// Function to spawn a command from a cmd_entry_t
pid_t spawn_command(cmd_entry_t *cmd, char *envp[]) {
    pid_t pid = spawn(cmd->argv[0], cmd->argv, envp);
    if (pid < 0) {
        syslog_error("Failed to spawn %s", cmd->argv[0]);
    } else {
        syslog_info("Spawned %s with pid %d", cmd->argv[0], pid);
        cmd->pid = pid;
        cmd->active = true;
        cmd->spawned_once = true; // Mark as spawned for 'once' commands
    }

    if (cmd->type == CMD_TYPE_WAIT) {
        int status = 0;
        syslog_info("waiting for child with pid %d", pid);
        waitpid(pid, &status, 0);
        syslog_info("child with pid %d exited, status=%d", pid, status);
    }
    return pid;
}

int main(int argc, char *argv[], char *envp[]) {
    syslog_info("init running...");

    cmd_list_t *init_commands = load_and_parse_initrc_commands();
    if (init_commands == NULL) {
        syslog_critical("Failed to load and parse initrc commands, but continuing...");
        // Continue even if parsing failed, maybe initrc is empty or corrupted
        init_commands = (cmd_list_t *)malloc(sizeof(cmd_list_t));
        if (!init_commands) fatal("Failed to allocate empty cmd_list_t");
        cmd_list_init(init_commands);
    }
    
    char *fb_var = getenv("FRAMEBUFFER");
    bool is_gui = fb_var != NULL && strlen(fb_var) > 0;

    // Initial spawning of commands
    cmd_list_node_t *current = init_commands->head;
    while (current != NULL) {
        if (cmd_can_run(current->command, is_gui))
            spawn_command(current->command, envp);
        current = current->next;
    }

    // Main event loop for process management
    while (true) {

        // Check for exited children
        int status;
        pid_t exited_pid = wait(&status);
        if (exited_pid < 0) {
            syslog_debug("wait() --> %d, will sleep and wait for reparented children in the future", exited_pid);
            sleep(3);
            continue;
        }

        if (exited_pid > 0) {
            syslog_info("Child with pid %d exited with status %d", exited_pid, status);

            // Find the command that exited
            cmd_list_node_t *node = init_commands->head;
            while (node != NULL) {
                if (node->command->pid == exited_pid) {
                    node->command->active = false; // Mark as inactive

                    if (node->command->type == CMD_TYPE_REPEAT && cmd_can_run(node->command, is_gui)) {
                        syslog_info("Respawning repeated command %s", node->command->argv[0]);
                        spawn_command(node->command, envp); // Respawn
                    }
                    break;
                }
                node = node->next;
            }
        }
    }

    // This part should ideally never be reached in an init process
    syslog_critical("init is terminating unexpectedly");
    cmd_list_destroy(init_commands);
    free(init_commands);
    return 0;
}
