#include "vfs.h"
#include "palloc.h"
#include "tmpfs.h"
#include "../lib/string.h"


struct mount* rootfs;

struct filesystem* fs_list[MAX_FS];

struct filesystem tmpfs = {
    .name = "tmpfs",
    .setup_mount = tmpfs_setup_mount,
};

int vfs_lookup_parent(const char *pathname,
                      struct vnode **parent,
                      char *name);

int vfs_open(const char* pathname, int flags, struct file** target);
int vfs_close(struct file* file);
int vfs_write(struct file* file, const void* buf, size_t len);
int vfs_read(struct file* file, void* buf, size_t len);
int vfs_mkdir(const char* pathname);
int vfs_mount(const char* target, const char* filesystem);
int vfs_lookup(const char* pathname, struct vnode** target);


struct vnode* alloc_vnode() {
  struct vnode* node = (struct vnode*) alloc_by_size(sizeof(struct vnode));
      if (!node)
        return NULL;
  memset(node, 0, sizeof(struct vnode));
  return node;
}

int register_filesystem(struct filesystem* fs) {
    for (int i = 0; i < MAX_FS; i++) {
        if (fs_list[i]->name == NULL) {
            fs_list[i]->name = fs->name;
            fs_list[i]->setup_mount = fs->setup_mount;
            return i;
        }
    }
    return -1;
}

int vfs_open(const char* pathname, int flags, struct file** target) {
  struct vnode* vnode;
    if (vfs_lookup(pathname, &vnode) != 0 && flags & O_CREAT) {
        int pos = 0;
        for (int i = 0; i < strlen(pathname); i++)
            if (pathname[i] == '/')
                pos = i;
        char dirname[PATH_MAX] = {0};
        memcpy(dirname, pathname, pos);
        const char* filename = (pathname + pos + 1);
        if (vfs_lookup(dirname, &vnode) != 0)
            return -1;
        vnode->v_ops->create(vnode, &vnode, filename);
    }
    (*target) = alloc_by_size(sizeof(struct file));
    (*target)->flags = flags;
    vnode->f_ops->open(vnode, target);
    return 0; 
}

int vfs_close(struct file* file) {
  return file->f_ops->close(file);
}

int vfs_write(struct file* file, const void* buf, size_t len) {
  return file->f_ops->write(file, buf, len);
}

int vfs_read(struct file* file, void* buf, size_t len) {
  return file->f_ops->read(file, buf, len);
}


void vfs_init(void)
{
    register_filesystem(&tmpfs);

    rootfs = (struct mount*)alloc_by_size(sizeof(struct mount));

    if (rootfs == NULL)
      return;

    tmpfs.setup_mount(&tmpfs, rootfs);
}

int vfs_lookup(const char* pathname, struct vnode** target) {
    if (strlen(pathname) == 0) {
        *target = rootfs->root;
        return 0;
    }
    
    if (pathname == NULL || target == NULL)
        return -1;

    struct vnode* current = rootfs->root;
    struct vnode* next = NULL;

    while (*pathname == '/')
        pathname++;

    if (*pathname == '\0') {
        *target = current;
        return 0;
    }

    char component[TMPFS_MAX_FILE_NAME];

    while (*pathname != '\0') {
        int len = 0;

        while (pathname[len] != '\0' && pathname[len] != '/')
            len++;

        if (len >= TMPFS_MAX_FILE_NAME)
            return -1;

        memcpy(component, pathname, len);
        component[len] = '\0';

        int ret = current->v_ops->lookup(
            current, &next, component
        );

        if (ret < 0)
            return ret;

        current = next;
        next = NULL;

        pathname += len;

        while (*pathname == '/')
            pathname++;
    }

    *target = current;
    return 0;
}

int vfs_mkdir(const char* pathname)
{
    if (pathname == NULL || pathname[0] != '/')
        return -1;

    struct vnode* parent = NULL;
    char name[TMPFS_MAX_FILE_NAME];

    int ret = vfs_lookup_parent(pathname, &parent, name);
    if (ret < 0)
        return ret;

    if (parent->v_ops->mkdir == NULL)
        return -1;

    struct vnode* new_node = NULL;

    ret = parent->v_ops->mkdir(parent, &new_node, name);
    if (ret < 0)
        return ret;

    return 0;
}

int vfs_mount(const char* target, const char* filesystem)
{
    if (target == NULL || filesystem == NULL)
        return -1;

    struct vnode* mount_point = NULL;

    int ret = vfs_lookup(target, &mount_point);
    if (ret < 0)
        return ret;

    struct filesystem* fs = NULL;

    for (int i = 0; i < MAX_FS; i++) {
        if (strcmp(fs_list[i]->name, filesystem) == 0) {
            fs = fs_list[i];
            break;
        }
    }

    if (fs == NULL)
        return -1;

    struct mount* mount =
        alloc_by_size(sizeof(struct mount));

    if (mount == NULL)
        return -1;

    ret = fs->setup_mount(fs, mount);
    if (ret < 0) {
        return ret;
    }
    return 0;
}

int vfs_lookup_parent(const char *pathname,
                      struct vnode **parent,
                      char *name)
{
    const char *last = strrchr(pathname, '/');

    if (last == NULL)
        return -1;

    memcpy(name, last + 1, strlen(pathname));

    char parent_path[PATH_MAX];
    size_t len = last - pathname;

    if (len == 0) {
        memcpy(parent_path, "/", 1);
    } else {
        memcpy(parent_path, pathname, len);
        parent_path[len] = '\0';
    }

    return vfs_lookup(parent_path, parent);
}