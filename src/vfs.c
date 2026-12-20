/* ---------------------------------------------------------------------------
 * In-RAM VFS: fixed node table, absolute paths, files and directories.
 * ------------------------------------------------------------------------- */
#include "vfs.h"
#include "printf.h"
#include "string.h"

typedef struct {
    int used;
    int type;
    int parent;
    char name[VFS_NAME_LEN];
    char content[VFS_CONTENT_LEN];
} vfs_node_t;

static vfs_node_t nodes[VFS_MAX_NODES];
static u64 node_count;

static int find_child(int parent, const char *name)
{
    for (int index = 0; index < VFS_MAX_NODES; index++) {
        if (nodes[index].used && nodes[index].parent == parent &&
            strcmp(nodes[index].name, name) == 0)
            return index;
    }
    return -1;
}

static int alloc_node(const char *name, int type, int parent)
{
    if (strlen(name) >= VFS_NAME_LEN)
        return -1;

    for (int index = 0; index < VFS_MAX_NODES; index++) {
        if (nodes[index].used)
            continue;
        memset(&nodes[index], 0, sizeof(nodes[index]));
        nodes[index].used = 1;
        nodes[index].type = type;
        nodes[index].parent = parent;
        strcpy(nodes[index].name, name);
        node_count++;
        return index;
    }
    return -1;
}

/* mode: lookup only, create last file, create dirs, create last directory. */
static int resolve(const char *path, int create_dirs, int create_last, int last_type)
{
    char buffer[128];
    char *cursor;
    int parent = 0;

    if (path == 0 || path[0] != '/' || strlen(path) >= sizeof(buffer))
        return -1;
    strcpy(buffer, path);

    cursor = buffer + 1;
    while (*cursor) {
        char *token = cursor;
        int last;

        while (*cursor && *cursor != '/')
            cursor++;
        if (*cursor == '/') {
            *cursor = 0;
            cursor++;
        }
        last = (*cursor == 0);

        int index = find_child(parent, token);
        if (index < 0) {
            int type = VFS_DIR;
            if (last && create_last)
                type = last_type;
            else if (!create_dirs)
                return -1;
            index = alloc_node(token, type, parent);
            if (index < 0)
                return -1;
        } else if (!last && nodes[index].type != VFS_DIR) {
            return -1;
        }
        parent = index;
    }
    return parent;
}

static void copy_content(char *dst, const char *src)
{
    u64 index = 0;
    while (src[index] && index + 1 < VFS_CONTENT_LEN) {
        dst[index] = src[index];
        index++;
    }
    dst[index] = 0;
}

int vfs_init(void)
{
    memset(nodes, 0, sizeof(nodes));
    node_count = 0;
    alloc_node("/", VFS_DIR, -1);
    alloc_node("README", VFS_FILE, 0);
    copy_content(nodes[1].content, "LinOS-Lite RAM filesystem\n");
    alloc_node("docs", VFS_DIR, 0);
    copy_content(nodes[2].content, "system notes");
    kprintf("[M4] vfs ok\n");
    return 0;
}

int vfs_mkdir(const char *path)
{
    int index = resolve(path, 1, 1, VFS_DIR);
    return index < 0 ? -1 : 0;
}

int vfs_touch(const char *path)
{
    int index = resolve(path, 0, 1, VFS_FILE);
    if (index < 0 || nodes[index].type != VFS_FILE)
        return -1;
    return 0;
}

int vfs_write(const char *path, const char *content)
{
    int index = resolve(path, 0, 1, VFS_FILE);
    if (index < 0 || nodes[index].type != VFS_FILE)
        return -1;
    copy_content(nodes[index].content, content ? content : "");
    return 0;
}

int vfs_read(const char *path, char *buffer, u64 capacity)
{
    int index = resolve(path, 0, 0, VFS_FILE);
    if (index < 0 || nodes[index].type != VFS_FILE || capacity == 0)
        return -1;

    u64 length = strlen(nodes[index].content);
    if (length >= capacity)
        length = capacity - 1;
    for (u64 i = 0; i < length; i++)
        buffer[i] = nodes[index].content[i];
    buffer[length] = 0;
    return (int)length;
}

int vfs_remove(const char *path)
{
    char parent_path[128];
    const char *name;
    u64 length = strlen(path);

    if (length < 2 || path[0] != '/' || length >= sizeof(parent_path))
        return -1;

    const char *slash = 0;
    for (u64 i = 1; i < length; i++) {
        if (path[i] == '/')
            slash = path + i;
    }
    if (slash == 0) {
        parent_path[0] = '/';
        parent_path[1] = 0;
        name = path + 1;
    } else {
        u64 parent_len = (u64)(slash - path);
        for (u64 i = 0; i < parent_len; i++)
            parent_path[i] = path[i];
        parent_path[parent_len] = 0;
        name = slash + 1;
    }
    if (*name == 0)
        return -1;

    int parent = resolve(parent_path, 0, 0, VFS_DIR);
    if (parent < 0)
        return -1;
    int index = find_child(parent, name);
    if (index < 0)
        return -1;
    if (nodes[index].type == VFS_DIR) {
        for (int i = 0; i < VFS_MAX_NODES; i++) {
            if (nodes[i].used && nodes[i].parent == index)
                return -1;
        }
    }
    memset(&nodes[index], 0, sizeof(nodes[index]));
    node_count--;
    return 0;
}

int vfs_exists(const char *path)
{
    return resolve(path, 0, 0, VFS_FILE) >= 0;
}

void vfs_ls(const char *path)
{
    int directory = resolve(path, 0, 0, VFS_DIR);
    if (directory < 0) {
        kprintf("ls: %s: not found\n", path);
        return;
    }
    if (nodes[directory].type == VFS_FILE) {
        kprintf("ls: %s\n", nodes[directory].content);
        return;
    }
    for (int index = 0; index < VFS_MAX_NODES; index++) {
        if (nodes[index].used && nodes[index].parent == directory)
            kprintf("%s%s\n", nodes[index].name,
                    nodes[index].type == VFS_DIR ? "/" : "");
    }
}

void vfs_selftest(void)
{
    int failed = 0;
    char buffer[64];

    if (!vfs_exists("/README"))
        failed++;
    if (vfs_touch("/selftest") != 0 || vfs_write("/selftest", "ok") != 0)
        failed++;
    if (vfs_read("/selftest", buffer, sizeof(buffer)) < 0 ||
        strcmp(buffer, "ok") != 0)
        failed++;
    if (vfs_remove("/selftest") != 0)
        failed++;
    kprintf("[M4] vfs self-test: %s\n", failed ? "FAIL" : "PASS");
}

u64 vfs_node_count(void)
{
    return node_count;
}
