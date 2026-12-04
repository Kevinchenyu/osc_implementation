
#define TMPFS_MAX_FILE_NAME 16
#define TMPFS_MAX_DIR_ENTRY 16
#define TMPFS_MAX_FILE_SIZE 4096

int tmpfs_setup_mount(struct filesystem* fs, struct mount* mount);