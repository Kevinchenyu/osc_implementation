#include <stddef.h>

#define O_CREAT 00000100
#define MAX_FS 16
#define PATH_MAX 16

struct filesystem;
struct mount;

struct filesystem {
  const char* name;
  int (*setup_mount)(struct filesystem* fs, struct mount* mount);
};

struct mount {
  struct vnode* root;
  struct filesystem* fs;
};

struct vnode {
  struct mount* mount;
  struct vnode_operations* v_ops;
  struct file_operations* f_ops;
  void* internal;
};

// file handle
struct file {
  struct vnode* vnode;
  size_t f_pos;  // RW position of this file handle
  struct file_operations* f_ops;
  int flags;
};

struct file_operations {
  int (*open)(struct vnode* file_node, struct file** target);
  int (*close)(struct file* file);
  int (*read)(struct file* file, void* buf, size_t len);
  int (*write)(struct file* file, const void* buf, size_t len);
  long (*lseek64)(struct file* file, long offset, int whence);
};

struct vnode_operations {
  int (*lookup)(struct vnode* dir_node, struct vnode** target,
                const char* component_name);
  int (*create)(struct vnode* dir_node, struct vnode** target,
                const char* component_name);
  int (*mkdir)(struct vnode* dir_node, struct vnode** target,
               const char* component_name);
};