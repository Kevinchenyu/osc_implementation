#include "vfs.h"
#include "tmpfs.h"
#include "palloc.h"
#include "../lib/string.h"

enum fsnode_type { FS_DIR, FS_FILE };

struct tmpfs_vnode {
    enum fsnode_type type;
    char name[TMPFS_MAX_FILE_NAME];
    struct vnode* entry[TMPFS_MAX_DIR_ENTRY];
    char* data;
    size_t size;
};

int tmpfs_open(struct vnode* file_node, struct file** target);
int tmpfs_close(struct file* file);
int tmpfs_read(struct file* file, void* buf, size_t len);
int tmpfs_write(struct file* file, const void* buf, size_t len);
int tmpfs_lookup(struct vnode* dir_node, struct vnode** target,
                const char* component_name);
int tmpfs_create(struct vnode* dir_node, struct vnode** target,  const char* component_name);

struct file_operations tmpfs_file_ops = {.open = tmpfs_open,
                                         .close = tmpfs_close,
                                         .read = tmpfs_read,
                                         .write = tmpfs_write};

struct vnode_operations tmpfs_vnode_ops = {.lookup = tmpfs_lookup, .create = tmpfs_create};

struct vnode* tmpfs_create_vnode(enum fsnode_type type) {
    struct tmpfs_vnode* t_node = (struct tmpfs_vnode*) alloc_by_size(sizeof(struct tmpfs_vnode));
    if (t_node == NULL)
        return NULL;

    struct vnode* vnode = (struct vnode*) alloc_by_size(sizeof(struct vnode));
    if (vnode == NULL) {
        free((void*) t_node);
        return NULL;
    }
    memset(t_node, 0, sizeof(*t_node));
    memset(vnode, 0, sizeof(*vnode));
    t_node->type = type;
   
    vnode->v_ops = &tmpfs_vnode_ops;
    vnode->f_ops = &tmpfs_file_ops;
    vnode->internal = (void*) t_node;
    return vnode;
}

int tmpfs_setup_mount(struct filesystem* fs, struct mount* mount) {
  struct vnode* root = tmpfs_create_vnode(FS_DIR);
  if (root == NULL)
    return -1;
  root->mount = mount;

  mount->root = root;
  mount->fs = fs;
  return 0;
}

int tmpfs_open(struct vnode* file_node, struct file** target) {
    (*target)->vnode = file_node;
    (*target)->f_ops = &tmpfs_file_ops;
    (*target)->f_pos = 0;
    return 0;
}

int tmpfs_close(struct file* file) {
    free(file);
    return 0;
}

int tmpfs_read(struct file* file, void* buf, size_t len) {
    if (file == NULL || len <= 0)
        return 0;
    struct tmpfs_vnode* t_vnode = (struct tmpfs_vnode*) file->vnode->internal;
    if (file->f_pos >= t_vnode->size)
        return 0;
    size_t remain = t_vnode->size - file->f_pos;
    len = remain < len ? remain : len;
    
    memcpy(buf, &t_vnode->data[file->f_pos], len);
    file->f_pos += len;
    return len;
}

int tmpfs_write(struct file* file, const void* buf, size_t len) {
    if (file == NULL || len == 0 || file->f_pos >= TMPFS_MAX_FILE_SIZE)
        return 0;
    struct tmpfs_vnode* t_vnode = (struct tmpfs_vnode*) file->vnode->internal;
    if (t_vnode == NULL || t_vnode->data == NULL)
        return -1;

    if (len > TMPFS_MAX_FILE_SIZE - file->f_pos)
        len = TMPFS_MAX_FILE_SIZE - file->f_pos;

    if (file->f_pos+len > t_vnode->size)
        t_vnode->size = file->f_pos + len;

    memcpy(&t_vnode->data[file->f_pos], buf, len);
    file->f_pos += len;
    return len;
}

int tmpfs_lookup(struct vnode* dir_node,
                 struct vnode** target,
                 const char* component_name) {
    struct tmpfs_vnode* dentry = dir_node->internal;
    for (int i = 0; i < TMPFS_MAX_DIR_ENTRY; i++) {
        if (!dentry->entry[i])
            return -1;
        struct tmpfs_vnode* inode = dentry->entry[i]->internal;
        if (!strcmp(inode->name, component_name)) {
            *target = dentry->entry[i];
            return 0;
        }
    }
    return -1;
}

int tmpfs_create(struct vnode* dir_node, struct vnode** target,  const char* component_name) {
    struct vnode* file_node = tmpfs_create_vnode(FS_FILE);
    if (file_node == NULL)
        return -1;
    struct tmpfs_vnode* dentry = dir_node->internal;
    for (int i = 0; i < TMPFS_MAX_DIR_ENTRY; i++) {
        if (!dentry->entry[i]) {
            dentry->entry[i] = file_node;
            struct tmpfs_vnode* entry = file_node->internal;
            memcpy(entry->name, component_name, strlen(component_name));
            *target = file_node;
            return 0;
        }
        struct tmpfs_vnode* inode = dentry->entry[i]->internal;
        if (!strcmp(inode->name, component_name)) {
            *target = dentry->entry[i];
            return -1;
        }
    }          
    return -1;     
}

