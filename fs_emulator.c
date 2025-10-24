#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>

#define MAX_INODES 1024
#define NAME_LEN 32
#define INODES_LIST "inodes_list"

typedef struct {
    uint32_t index;
    char type;
} inode_entry_t;

inode_entry_t inodes[MAX_INODES];
int inode_count = 0;
uint32_t cwd = 0;

char *uint32_to_str(uint32_t i) {
    int length = snprintf(NULL, 0, "%u", i);
    char *str = malloc(length + 1);
    if (!str) return NULL;
    snprintf(str, length + 1, "%u", i);
    return str;
}

int entry_exists(char *name) {
    char *dirfile = uint32_to_str(cwd);
    if (!dirfile) { perror("malloc"); exit(1); }
    FILE *fp = fopen(dirfile, "rb");
    free(dirfile);
    if (!fp) return 0;
    uint32_t dummy;
    char entry_name[NAME_LEN + 1];
    while (fread(&dummy, sizeof(uint32_t), 1, fp) == 1) {
        fread(entry_name, NAME_LEN, 1, fp);
        entry_name[NAME_LEN] = '\0';
        if (strncmp(entry_name, name, NAME_LEN) == 0) {
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);
    return 0;
}

void load_inodes(void) {
    FILE *fp = fopen(INODES_LIST, "rb");
    if (!fp) { perror("fopen inodes_list"); exit(1); }
    while (inode_count < MAX_INODES) {
        uint32_t idx;
        char t;
        if (fread(&idx, sizeof(uint32_t), 1, fp) != 1) break;
        if (fread(&t, sizeof(char), 1, fp) != 1) break;
        if (idx < MAX_INODES && (t == 'd' || t == 'f')) {
            inodes[inode_count].index = idx;
            inodes[inode_count].type = t;
            inode_count++;
        }
    }
    fclose(fp);
}

void save_inodes(void) {
    FILE *fp = fopen(INODES_LIST, "wb");
    if (!fp) { perror("fopen inodes_list"); exit(1); }
    for (int i = 0; i < inode_count; i++) {
        fwrite(&inodes[i].index, sizeof(uint32_t), 1, fp);
        fwrite(&inodes[i].type, sizeof(char), 1, fp);
    }
    fclose(fp);
}

int find_inode(uint32_t idx) {
    for (int i = 0; i < inode_count; i++)
        if (inodes[i].index == idx) return i;
    return -1;
}

void cmd_ls(void) {
    uint32_t ent;
    char name[NAME_LEN + 1];
    char *filename = uint32_to_str(cwd);
    if (!filename) { perror("malloc"); exit(1); }
    FILE *fp = fopen(filename, "rb");
    free(filename);
    if (!fp) {
        printf("Not a directory\n");
        return;
    }
    while (fread(&ent, sizeof(uint32_t), 1, fp) == 1) {
        fread(name, NAME_LEN, 1, fp);
        name[NAME_LEN] = '\0';
        printf("%u %s\n", ent, name);
    }
    fclose(fp);
}

void cmd_cd(char *name) {
    uint32_t ent;
    char nm[NAME_LEN + 1];
    char *filename = uint32_to_str(cwd);
    if (!filename) { perror("malloc"); exit(1); }
    FILE *fp = fopen(filename, "rb");
    free(filename);
    if (!fp) {
        printf("Not a directory\n");
        return;
    }
    while (fread(&ent, sizeof(uint32_t), 1, fp) == 1) {
        fread(nm, NAME_LEN, 1, fp);
        nm[NAME_LEN] = '\0';
        if (strncmp(nm, name, NAME_LEN) == 0) {
            int idx = find_inode(ent);
            if (idx >= 0 && inodes[idx].type == 'd') {
                cwd = ent;
            } else {
                printf("Not a directory\n");
            }
            fclose(fp);
            return;
        }
    }
    fclose(fp);
    printf("No such entry\n");
}

void cmd_mkdir(char *name) {
    if (strlen(name) > NAME_LEN) {
        printf("Name too long\n");
        return;
    }
    if (entry_exists(name)) {
        printf("Entry already exists\n");
        return;
    }
    uint32_t newidx;
    for (newidx = 0; newidx < MAX_INODES; newidx++)
        if (find_inode(newidx) < 0) break;
    if (newidx >= MAX_INODES) {
        printf("No free inode\n");
        return;
    }
    inodes[inode_count].index = newidx;
    inodes[inode_count].type = 'd';
    inode_count++;

    char *fname1 = uint32_to_str(newidx);
    if (!fname1) { perror("malloc"); exit(1); }
    FILE *fp = fopen(fname1, "wb");
    free(fname1);
    if (!fp) { perror("fopen"); exit(1); }

    uint32_t dot = newidx;
    uint32_t dotdot = cwd;
    char names[NAME_LEN] = {0};
    strncpy(names, ".", NAME_LEN);
    fwrite(&dot, sizeof(uint32_t), 1, fp);
    fwrite(names, NAME_LEN, 1, fp);
    memset(names, 0, NAME_LEN);
    strncpy(names, "..", NAME_LEN);
    fwrite(&dotdot, sizeof(uint32_t), 1, fp);
    fwrite(names, NAME_LEN, 1, fp);
    fclose(fp);

    char *fname2 = uint32_to_str(cwd);
    if (!fname2) { perror("malloc"); exit(1); }
    fp = fopen(fname2, "ab");
    free(fname2);
    if (!fp) { perror("fopen"); exit(1); }
    fwrite(&newidx, sizeof(uint32_t), 1, fp);
    memset(names, 0, NAME_LEN);
    strncpy(names, name, NAME_LEN);
    fwrite(names, NAME_LEN, 1, fp);
    fclose(fp);
}

void cmd_touch(char *name) {
    if (strlen(name) > NAME_LEN) {
        printf("Name too long\n");
        return;
    }
    if (entry_exists(name)) {
        return;
    }
    uint32_t newidx;
    for (newidx = 0; newidx < MAX_INODES; newidx++)
        if (find_inode(newidx) < 0) break;
    if (newidx >= MAX_INODES) {
        printf("No free inode\n");
        return;
    }
    inodes[inode_count].index = newidx;
    inodes[inode_count].type = 'f';
    inode_count++;

    char *fname1 = uint32_to_str(newidx);
    if (!fname1) { perror("malloc"); exit(1); }
    FILE *fp = fopen(fname1, "wb");
    free(fname1);
    if (!fp) { perror("fopen"); exit(1); }
    fwrite(name, strlen(name), 1, fp);
    fclose(fp);

    char *fname2 = uint32_to_str(cwd);
    if (!fname2) { perror("malloc"); exit(1); }
    fp = fopen(fname2, "ab");
    free(fname2);
    if (!fp) { perror("fopen"); exit(1); }
    fwrite(&newidx, sizeof(uint32_t), 1, fp);
    char names[NAME_LEN] = {0};
    strncpy(names, name, NAME_LEN);
    fwrite(names, NAME_LEN, 1, fp);
    fclose(fp);
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <fs_dir>\n", argv[0]);
        return 1;
    }
    if (chdir(argv[1]) < 0) {
        perror("chdir");
        return 1;
    }
    load_inodes();
    int root_idx = find_inode(0);
    if (root_idx < 0 || inodes[root_idx].type != 'd') {
        fprintf(stderr, "Root not dir\n");
        return 1;
    }
    cwd = 0;
    char line[128];
    while (1) {
        printf("> ");
        if (!fgets(line, sizeof(line), stdin))  
            break;

        char *p = line;
        while (*p == ' ' || *p == '\t')  
            p++;
        if (*p == '\0' || *p == '\n')  
            continue;

        char *cmd = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n')  
            p++;
        if (*p) {
            *p = '\0';     
            p++;
        }

        while (*p == ' ' || *p == '\t')  
            p++;
        char *arg = (*p && *p != '\n') ? p : NULL;
        if (arg) {
            char *q = arg;
            while (*q && *q != ' ' && *q != '\t' && *q != '\n')
                q++;
            *q = '\0';
        }

        if (strcmp(cmd, "exit") == 0) {
            break;
        } else if (strcmp(cmd, "ls") == 0) {
            cmd_ls();
        } else if (arg && strcmp(cmd, "cd") == 0) {
            cmd_cd(arg);
        } else if (arg && strcmp(cmd, "mkdir") == 0) {
            cmd_mkdir(arg);
        } else if (arg && strcmp(cmd, "touch") == 0) {
            cmd_touch(arg);
        } else {
            printf("Unknown or missing arg\n");
        }
    }

    save_inodes();
    return 0;
}