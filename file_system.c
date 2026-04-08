/*
 * file:        homework.c
 * description: skeleton file for CS 5600 system
 *
 * CS 5600, Computer Systems, Northeastern CCIS
 * Peter Desnoyers, November 2019
 */

#define FUSE_USE_VERSION 35
#define _FILE_OFFSET_BITS 64

#include <stdlib.h>
#include <stddef.h>
#include <unistd.h>
#include <fuse3/fuse.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <assert.h>

#include "lab4fs.h"

#define stat(a,b) error do not use stat()
#define open(a,b) error do not use open()
#define read(a,b,c) error do not use read()
#define write(a,b,c) error do not use write()

/* to access the disk, use the following function:
 *   void block_read(void *buf, int blknum);
 */

/* init - this is called once by the FUSE framework at startup. 
 */
void* fs_init(struct fuse_conn_info *ignore, struct fuse_config *cfg)
{
    cfg->direct_io = 1;         /* do not remove */
    /* I don't think you need anything else here */
    return NULL;
}

/* to split the path you can use the 'split' function provided to you,
 * which has a similar interface to the 'parse' function in Lab 2.
 */
extern int split(const char *path, char **pathv, int pathv_len,
                 char *buf, int buf_len);

/* you can use it like this:
 */
void split_demo_func(const char *path) 
{
    char buf[PATH_MAX];
    char *names[20];            /* longest path tested is 4 parts, I think */
    int n_names = split(path, names, 20, buf, sizeof(buf));
    for (int i = 0; i < n_names; i++)
        printf("path component %d: '%s'\n", i, names[i]);
}

/* Note on path translation errors:
 * In addition to the method-specific errors listed below, almost
 * every method can return one of the following errors if it fails to
 * locate a file or directory corresponding to a specified path.
 *
 * ENOENT - a component of the path doesn't exist.
 * ENOTDIR - an intermediate component of the path (e.g. 'b' in
 *           /a/b/c) is not a directory
 */

/* Deliverables: You will need to implement the following functions:
 *   fs_getattr
 *   fs_readdir
 *   fs_read
 */

/* Deliverable 1 - getattr
 * getattr - get file or directory attributes into a "struct stat".
 *  for an overly detailed description of the fields in 'struct stat', 
 *  see 'man 3type stat'.
 *
 * You should:
 *  1. parse the path given by "const char *path",
 *     find the inode of the specified file and read it in
 *  2. zero out the "struct stat", then copy inode's information:
 *    st_mode   : mode;
 *    st_ino    : inode number
 *    st_nlink  : 1;
 *    st_uid    : uid;
 *    st_gid    : gid;
 *    st_size   : size;
 *    st_atime, st_mtime, st_ctime : mtime;
 *  3. and return:
 *     * success - return 0
 *     * errors - path translation, ENOENT
 *
 *  hints:
 *  - use the "split(...)" helper function
 *  - it will be useful to create your own helper function to
 *    translate a path to an inode number
 *  - the translate function might be easier if you factor out a
 *    helper function to search an array of directory entries.
 */
int32_t translate(struct fs_dirent *dirents, const char *target) {
    
    for (int i = 0; i < 128; i++) {
        if(dirents[i].in_use) {
            if(strcmp(dirents[i].name, target)==0){
                return dirents[i].inode;
            }
        }
    }
    return 0;

}

int32_t parse(char **pathv, int n_names) {
    struct fs_inode cur_inode;
    char buf[FS_BLOCK_SIZE];
    int32_t cur_inode_num = 2;
    block_read(&cur_inode, cur_inode_num);

    for (int i = 0; i < n_names; i ++) {
        if(i < n_names) {
            if (!S_ISDIR(cur_inode.mode)) {
                return -ENOTDIR;
            }
        }

        int32_t data_block = cur_inode.ptrs[0];

        block_read(buf, data_block);

        struct fs_dirent *dirents = (struct fs_dirent *)buf;

        cur_inode_num = translate(dirents, pathv[i]);

        if (cur_inode_num == 0) {
            return 0;
        }

        if (i < n_names - 1) {
            block_read(&cur_inode, cur_inode_num);
        }
        
    }
    return cur_inode_num;

}

int fs_getattr(const char *path, struct stat *sb, struct fuse_file_info *ignore)
{
    char buf[PATH_MAX];
    char *names[20];
    int n_names = split(path, names, 20, buf, sizeof(buf));

    int32_t dest_inode_num = parse(names, n_names);
    
    if (dest_inode_num < 0){
	    return -ENOTDIR;
    }
    if (dest_inode_num == 0) {
        return -ENOENT;
    }

    struct fs_inode dest_inode;

    memset(sb, 0, sizeof(struct stat));
    
    block_read(&dest_inode, dest_inode_num);

    sb->st_mode = dest_inode.mode;
    sb->st_ino = dest_inode_num;
    sb->st_nlink = 1;
    sb->st_uid = dest_inode.uid;
    sb->st_gid = dest_inode.gid;
    sb->st_size = dest_inode.size;
    sb->st_atime = dest_inode.mtime;
    sb->st_ctime = dest_inode.mtime;
    sb->st_mtime = dest_inode.mtime;
    
    return 0;
    
}

/* Deliverable 2:
 * readdir - get directory contents.
 *
 * for each valid entry in the directory, call the filler function:
 *     filler(ptr, <name>, NULL, 0, 0)
 * where
 *   - "ptr" is the second argument to fs_readdir
 *   - <name> is the name of the file/dir (the name in the direntry)
 *
 * success - return 0
 * errors - path resolution, ENOTDIR, ENOENT
 *
 * ignore the "offset", "fi", and "flags" arguments
 */
int fs_readdir(const char *path, void *ptr, fuse_fill_dir_t filler,
               off_t offset, struct fuse_file_info *fi,
               enum fuse_readdir_flags flags)
{
    char path_buf[PATH_MAX];
    char *names[20];
    int n_names = split(path, names, 20, path_buf, sizeof(path_buf));

    int32_t dest_inode_num = parse(names, n_names);
    
    if (dest_inode_num == 0) {
        return -ENOENT;
    }

    if (dest_inode_num < 0) {
        return -ENOTDIR; 
    }

    struct fs_inode dest_inode;
    block_read(&dest_inode, dest_inode_num);

    if (!S_ISDIR(dest_inode.mode)) {
        return -ENOTDIR;
    }

    char buf[FS_BLOCK_SIZE];
    int32_t data_block = dest_inode.ptrs[0];

    block_read(buf, data_block);

    struct fs_dirent *dirents = (struct fs_dirent*)buf;

    for(int i = 0; i<128; i++) {
        if (dirents[i].in_use) {
            filler(ptr, dirents[i].name, NULL,0 , 0);
        }
    }
    return 0;
}


/* Deliverable 3:
 * read - read data from a file, return # bytes read
 * returns the number of bytes read, which will be #requested, except:
 *   - if offset >= file len, return 0
 *   - if offset+len > file len, return #bytes from offset to EOF
 *   - on error, return <0
 *
 * success: returns number of bytes read (between 0 and 'len')
 * errors - path resolution, ENOENT, EISDIR
 */
int fs_read(const char *path, char *buf, size_t len, off_t offset,
	    struct fuse_file_info *fi)
{
    char path_buf[PATH_MAX];
    char *names[20];
    int n_names = split(path, names, 20, path_buf, sizeof(path_buf));

    int32_t dest_inode_num = parse(names, n_names);
    
    if (dest_inode_num == 0) {
        return -ENOENT;
    }

    if (dest_inode_num < 0) {
        return -ENOTDIR; 
    }

    struct fs_inode dest_inode;
    block_read(&dest_inode, dest_inode_num);

    if (S_ISDIR(dest_inode.mode)) {
        return -EISDIR;
    }

    if (offset >= dest_inode.size) {
        return 0;
    }

    off_t remain_infile_bytes = dest_inode.size - offset;
    size_t remain_bytes_read = len;

    if ((off_t)len > remain_infile_bytes) {
        remain_bytes_read = (size_t)remain_infile_bytes;
    }

    int32_t cur_block_num = offset/FS_BLOCK_SIZE;
    size_t total_bytes_read = 0;
    int block_usage = 0;
    int inblock_offset = offset % FS_BLOCK_SIZE;
    char file_buf[FS_BLOCK_SIZE];

    while(remain_bytes_read > 0){
        
        int block_remain = FS_BLOCK_SIZE;
        block_read(&file_buf, dest_inode.ptrs[cur_block_num]);
        
        if (total_bytes_read == 0) {
            block_remain -= (int)inblock_offset;
            block_usage = ((int)remain_bytes_read > block_remain) ? block_remain : (int)remain_bytes_read;        
            memcpy(buf + total_bytes_read, file_buf + inblock_offset, block_usage);
            remain_bytes_read -= (size_t)block_usage;
            total_bytes_read += (size_t)block_usage;
        }
        else {
            block_usage = ((int)remain_bytes_read > block_remain) ? block_remain : (int)remain_bytes_read;
            memcpy(buf + total_bytes_read, file_buf, block_usage);
            remain_bytes_read -= (size_t)block_usage;
            total_bytes_read += (size_t)block_usage;
        }

        cur_block_num++;


    }

    return total_bytes_read;

}


struct fuse_operations fs_ops = {
    .init = fs_init,
    .getattr = fs_getattr,
    .readdir = fs_readdir,
    .read = fs_read,
};
