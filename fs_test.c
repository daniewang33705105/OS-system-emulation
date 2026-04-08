/*
 * test skeleton for read-only Lab 4 file system
 */

#define FUSE_USE_VERSION 30
#define _FILE_OFFSET_BITS 64

#include <stdlib.h>
#include <stddef.h>
#include <stdbool.h>
#include <unistd.h>
#include <fuse3/fuse.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <assert.h>

extern void block_init(char *file);
extern struct fuse_operations fs_ops;

/* functions to compare directory contents
 *
 * sets are represented by NULL-terminated arrays of 'char*', e.g. 
 * the set {"abc", "def"} would be a 3-item array:
 *    char *set[] = {
 *      [0] = "abc", 
 *      [1] = "def", 
 *      [2] = NULL};
 * 
 * you're given the following functions that work on these:
 *   contains(element, set) - true if `set` contains `element`
 *   is_subset_of(subset, set) - what it says
 *   sets_are_equal(set1, set2)
 *
 * finally you're given a callback ("filler" function which you can pass 
 * to your readdir method, and which will save the directory names in 
 * this format
 * 
 */
bool contains(char *element, char **set)
{
    for (int i = 0; set[i] != NULL; i++)
        if (!strcmp(element, set[i]))
            return true;
    return false;
}

bool is_subset_of(char **subset, char **set)
{
    for (int i = 0; subset[i] != NULL; i++)
        if (!contains(subset[i], set))
            return false;
    return true;
}

bool equal_sets(char **set1, char **set2)
{
    return is_subset_of(set1, set2) && is_subset_of(set2, set1);
}

/* data structure and callback for reading a directory through the
 * C FUSE interface. (C doesn't do iterators, so this is UGLY)
 */
struct dir_contents {
    char buf[4096];
    char *bufptr;
    int   n_entries;
    char *names[20];
    int   modes[20];
    int   sizes[20];
};

/* use `my_filler like this:
 *    char *names[20];     // 20 should be enough
 *    char **ptr = names;
 *    int retval = fs_ops.readdir(path, &ptr, my_filler, 0, NULL, 0);
 * 
 * note that this is a great big memory leadk, since it allocates
 * memory for each name and doesn't free it. That's OK, it's just a test.
 */
int my_filler(void *ptr, const char *name,
              const struct stat *stbuf, off_t off,
              enum fuse_fill_dir_flags flags)
{
    char ***_ptr = ptr;
    char *_name = strdup(name);
    *(*_ptr)++ = _name;
    *(*_ptr) = NULL;
    return 0;
}

/* The tests themselves. These are examples of data-driven tests,
 * using tables to hold information used in the test function itself.
 * The end of the table is indicated by an entry with path==NULL
 */

/* TEST 1 - file/directory mode and size
 */
struct test1 {
    char *path;
    int mode;
    int size;
} t1[] = {
    {"/", 0040777, 4096},       /* all dirs are 4096 bytes */
    {"/dir", 0040777, 4096},
    {"/dir1", 0040755, 4096},
    {"/dir1/subdir", 0040755, 4096},
    {"/dir-with-long-name", 0040755, 4096},
    {"/dir2", 0040755, 4096},

    {"/dir/file1", 0100777, 100},
    {"/dir/file2", 0100755, 1200},
    {"/dir/file3", 0100777, 10111},

    {"/dir1/long-file-name", 0100777, 1025},

    {"/file.1", 0100777, 900},
    {"/file.2", 0100640, 2000},

    {"/dir-with-long-name/2nd-file-with-long-name", 0100777, 200},

    {"/dir2/twentyfive-character-name", 0100777, 100},
    {"/dir2/twenty-six--character-name", 0100777, 100},

    {NULL, 0, 0}
};

void test1(void)
{
    printf("test 1: getattr:\n");
    struct stat sb;
    for (int i = 0; t1[i].path != NULL; i++) {
        int retval = fs_ops.getattr(t1[i].path, &sb, NULL);
        assert(retval == 0);    /* test1 is all valid paths */
        assert(sb.st_mode == t1[i].mode);
        assert(sb.st_size == t1[i].size);
    }
    printf("  OK\n");
}

/* here's the full list:
 *  "/", 040777, 4096
 *  "/dir", 040777, 4096
 *  "/dir/file1", 0100777, 100
 *  "/dir/file2", 0100755, 1200
 *  "/dir/file3", 0100777, 10111
 *  "/dir1", 040755, 4096
 *  "/dir1/long-file-name", 0100777, 1025
 *  "/dir1/subdir", 040755, 4096
 *  "/file.1", 0100777, 900
 *  "/dir-with-long-name", 040755, 4096
 *  "/dir-with-long-name/2nd-file-with-long-name", 0100777, 200
 *  "/dir2", 040755, 4096
 *  "/dir2/twentyfive-character-name", 0100777, 100
 *  "/dir2/twenty-six--character-name", 0100777, 100
 *  "/file.2", 0100640, 2000
 */

/* TEST 2 - directory contents
 */
struct test2 {
    char *path;                 /* it's a global variable, so */
    char *results[20];          /* uninitialized entries will be NULL */
} t2[] = {
    {"/", {"dir", "dir1", "dir2", "dir-with-long-name", "file.1", "file.2",NULL}},
    {"/dir", {"file1", "file2", "file3",NULL}},
    {"/dir1", {"long-file-name", "subdir",NULL}},
    {"/dir-with-long-name", {"2nd-file-with-long-name",NULL}},
    {"/dir2", {"twentyfive-character-name", "twenty-six--character-name",NULL}},
    {NULL, {NULL}}
};

void test2(void)
{
    printf("test 2: directory contents:\n");
    for (int i = 0; t2[i].path != NULL; i++) {
        char *names[20];
        char **ptr = names;
        int retval = fs_ops.readdir(t2[i].path, &ptr, my_filler, 0, NULL, 0);
        assert(retval == 0);
	for (int j = 0; names[j] != NULL; j++) {
        	printf("%d",i);
		printf("Name %d: %s\n", j, names[j]);
   	 }
	
        assert(equal_sets(t2[i].results, names));
    }
    printf("  OK\n");
}

/* all directory contents:
 *  "/", {"dir", "dir1", "dir2", "dir-with-long-name", "file.1", "file.2"}
 *  "/dir", {"file1", "file2", "file3"}
 *  "/dir1", {"long-file-name", "subdir"}
 *  "/dir1/subdir", {}
 *  "/dir-with-long-name", {"2nd-file-with-long-name"}
 *  "/dir2", {"twentyfive-character-name", "twenty-six--character-name"}
 */

/* TEST 3 - file contents with different read sizes/offsets
 */

// 16-bit Fletcher checksum
unsigned short cksum(void *_buf, int len)
{
    unsigned char *buf = _buf;
    int sum1 = 0, sum2 = 0;
    for (int i = 0; i < len; i++) {
        sum1 = (sum1 + buf[i]) % 255;
        sum2 = (sum2 + sum1) % 255;
    }
    return (sum2 << 8) | sum1;
}

struct test3 {
    char *path;
    int len;
    int cksum;
} t3[] = {
    {"/dir/file3", 10111, 0x86f4}, /* this is the hard one */
    {"/dir/file1", 100, 0xb79f},
    {"/dir/file2", 1200, 0xb342},
    {"/dir/file3", 10111, 0x86f4},
    {"/dir1/long-file-name", 1025, 0x0d45},
    {"/file.1", 900, 0x5a4e},
    {"/dir-with-long-name/2nd-file-with-long-name", 200, 0x8e82},
    {"/dir2/twentyfive-character-name", 100, 0x752c},
    {"/dir2/twenty-six--character-name", 100, 0xd49e},
    {"/file.2", 2000, 0xc09b},
    {NULL, 0, 0}
};

int read_file_by(void *_buf, char *path, int readlen)
{
    int offset = 0;
    char *buf = _buf;           /* silence compiler warning */
    while (true) {
        int len = fs_ops.read(path, buf, readlen, offset, NULL);
        if (len < 0)
            return len;
        if (len < readlen)
            return offset+len;
        offset += len;
        buf += len;
    }
}

/* called with different values of 'n' from main.
 */
void test3(int n)
{
    char buf[11000];            /* longest file is 10111 bytes */
    printf("test 3: file contents, %d-byte reads:\n", n);
    for (int i = 0; t3[i].path != NULL; i++) {
        printf(" %s %d 0x%x\n", t3[i].path, t3[i].len, t3[i].cksum);
        int len = read_file_by(buf, t3[i].path, n);
        assert(len >= 0);
        int sum = cksum(buf, len);
        assert(t3[i].len == len);
        assert(t3[i].cksum == sum);
    }
    printf("  OK\n");
}

/* file, length, checksum:
 *   "/dir/file1", 100, 0xb79f
 *   "/dir/file2", 1200, 0xb342
 *   "/dir/file3", 10111, 0x86f4
 *   "/dir1/long-file-name", 1025, 0x0d45
 *   "/file.1", 900, 0x5a4e
 *   "/dir-with-long-name/2nd-file-with-long-name", 200, 0x8e82
 *   "/dir2/twentyfive-character-name", 100, 0x752c
 *   "/dir2/twenty-six--character-name", 100, 0xd49e
 *   "/file.2", 2000, 0xc09b
 */

/* TEST 4: various error cases
 */
struct test4 {
    char *path;
    bool do_getattr;
    bool do_read;
    bool do_readdir;
    int  error;
} t4[] = {
    {"/bad-file-name", true, true, true, ENOENT},
    {"/file.2/abc", true, true, true, ENOTDIR},
    {"/dir-with-long-name/bad-name" , true, true, true, ENOENT},
    {NULL}
};

void test4(void)
{
    struct test4 *t;
    int rc;

    for (t = t4; t->path != NULL; t++) {

        if (t->do_getattr) {
            struct stat sb;
            
            rc = fs_ops.getattr(t->path, &sb, NULL); 
            
            if (rc != -t->error) {
                printf("FAIL: getattr(\"%s\") returned %d, expected %d (%s)\n", 
                       t->path, rc, -t->error, strerror(t->error));
            } else {
                printf("PASS: getattr(\"%s\") returned expected error %d\n", t->path, rc);
            }
        }

        if (t->do_read) {
            char dummy_buf[1]; 
            
            rc = fs_ops.read(t->path, dummy_buf, 1, 0, NULL);
            
            if (rc != -t->error) {
                printf("FAIL: read(\"%s\") returned %d, expected %d (%s)\n", 
                       t->path, rc, -t->error, strerror(t->error));
            } else {
                printf("PASS: read(\"%s\") returned expected error %d\n", t->path, rc);
            }
        }

        if (t->do_readdir) {
            
            rc = fs_ops.readdir(t->path, NULL, NULL, 0, NULL, 0);
            
            if (rc != -t->error) {
                printf("FAIL: readdir(\"%s\") returned %d, expected %d (%s)\n", 
                       t->path, rc, -t->error, strerror(t->error));
            } else {
                printf("PASS: readdir(\"%s\") returned expected error %d\n", t->path, rc);
            }
        }
        printf("---\n");
    }
}

/* error code tests - test with getattr, read, readdir
 *   /bad-file-name -> ENOENT
 *   /file.2/abc -> ENOTDIR
 *   /dir-with-long-name/bad-name -> ENOENT
 * and:
 *   read /dir -> EISDIR
 *   readdir /file.2 -> ENOTDIR
 *   read /dir1/subdir -> EISDIR
 *   readdir /dir/file1 -> ENOTDIR
 */

int main(int argc, char **argv)
{
    block_init("test.img");
    struct fuse_config cfg;     /* not used */
    fs_ops.init(NULL, &cfg);
    
    test1();
    test2();
    test3(4096);
    test3(555);                 /* <4096, doesn't divide 4096 evenly */
    test3(4977);                /* >4096, doesn't divide evenly */
    test4();
    
    printf("all tests passed\n");
}
