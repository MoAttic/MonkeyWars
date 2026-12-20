/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which layout a scheduler record or a message queue has on a 64-bit host (n64c_memory.h, n64c_os.h): the layout it was made
 * with, never one read off where it lies. A record is tagged host when the shim or a test builds it, and a queue is a
 * guest queue when n64c_guest_osCreateMesgQueue made it. A full table, an untagged record outside guest memory and a host
 * pointer that does not fit a message word are each a named stop (exit 78), run in a child. */
#include "../core/n64c_memory.h"
#include "../core/n64c_internal.h"
#include "../n64c_os.h"
#include "../core/n64c_guestq.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__linux__) && __SIZEOF_POINTER__ != 4
#include <sys/wait.h>
#include <unistd.h>

static int checks;
#define CHECK(value) do { checks++; if (!(value)) { fprintf(stderr,"FAIL guest_layout:%d: %s\n",__LINE__,#value); exit(1); } } while (0)

enum { RECORDS=256, GUEST_QUEUES=128, QUEUE_WORDS=6 };
static char host_objects[RECORDS+8];
static u32 queue_cells[(GUEST_QUEUES+1)*QUEUE_WORDS];
static u32 queue_slots[4];

static void untagged_record(void)
{
    char local=0;
    (void)n64c_record_is_host(&local);   /* on no guest memory and tagged by nobody: this stops */
    _exit(0);
}
static void tag_until_full(void)
{
    for (unsigned i=0;i<RECORDS;i++) n64c_host_record(host_objects+i);
    if (!n64c_record_is_host(host_objects+5)) _exit(1);
    n64c_host_record(host_objects+5);                       /* tagged twice takes one slot */
    n64c_host_record_release(host_objects+6);
    if (n64c_record_is_host(host_objects+5)!=1) _exit(2);
    n64c_host_record(host_objects+RECORDS);                 /* the released slot is reused */
    n64c_host_record(host_objects+RECORDS+1);               /* the table is full: this stops */
    _exit(0);
}
static void create_queues_until_full(void)
{
    for (unsigned i=0;i<GUEST_QUEUES;i++) n64c_guest_osCreateMesgQueue(queue_cells+i*QUEUE_WORDS,queue_slots,1);
    n64c_guest_osCreateMesgQueue(queue_cells+3*QUEUE_WORDS,queue_slots,1);   /* made again: the same record */
    n64c_guest_osCreateMesgQueue(queue_cells+GUEST_QUEUES*QUEUE_WORDS,queue_slots,1);   /* no record left: this stops */
    _exit(0);
}
static void send_wide_host_pointer(void)
{
    char local=0;
    n64c_guest_osCreateMesgQueue(queue_cells,queue_slots,2);
    if (osSendMesg((OSMesgQueue *)queue_cells,(OSMesg){.ptr=(void *)(uintptr_t)7},OS_MESG_NOBLOCK)!=0) _exit(1); /* a small integer is its own word */
    u32 word=0;
    if (n64c_guest_osRecvMesg((OSMesgQueue *)queue_cells,&word,OS_MESG_NOBLOCK)!=0 || word!=7) _exit(2);
    (void)osSendMesg((OSMesgQueue *)queue_cells,(OSMesg){.ptr=&local},OS_MESG_NOBLOCK); /* a host pointer past 32 bits: this stops */
    _exit(0);
}
static int run_child(void (*body)(void),char *text,size_t cap)
{
    int fds[2];
    if (pipe(fds)!=0) return -1;
    const pid_t pid=fork();
    if (pid==0) { close(fds[0]); dup2(fds[1],STDERR_FILENO); body(); _exit(0); }
    close(fds[1]);
    size_t used=0;
    ssize_t got;
    while (used+1<cap && (got=read(fds[0],text+used,cap-1-used))>0) used+=(size_t)got;
    text[used]=0;
    close(fds[0]);
    int status=0;
    if (waitpid(pid,&status,0)!=pid) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128+WTERMSIG(status);
}

int main(void)
{
    char text[256];
    CHECK(run_child(untagged_record,text,sizeof text)==78 && strstr(text,"boot-missing: record-layout-untagged"));
    CHECK(run_child(tag_until_full,text,sizeof text)==78 && strstr(text,"boot-missing: host-record-table-full"));
    CHECK(run_child(create_queues_until_full,text,sizeof text)==78 && strstr(text,"boot-missing: mesg-wait-table-full"));
    /* Synchronous loads use different stack addresses across match starts.
     * Keep one queue live as more than a table of completion queues come and go. */
    n64c_guest_osCreateMesgQueue(queue_cells,queue_slots,1);
    for (unsigned i=1;i<=GUEST_QUEUES;i++) {
        u32 *queue=queue_cells+i*QUEUE_WORDS;
        n64c_guest_osCreateMesgQueue(queue,queue_slots+1,1);
        CHECK(n64c_mesg_queue_is_guest(queue));
        n64c_guest_release_queue(queue);
        CHECK(!n64c_mesg_queue_is_guest(queue) && n64c_mesg_queue_is_guest(queue_cells));
    }
    n64c_guest_release_queue(queue_cells);
    CHECK(run_child(send_wide_host_pointer,text,sizeof text)==78 && strstr(text,"boot-missing: mesg-host-pointer"));
    /* a record is the layout it was tagged with: NULL is none, a tagged one is host until released */
    char local=0;
    CHECK(n64c_record_is_host(NULL)==0);
    n64c_host_record(&local);
    CHECK(n64c_record_is_host(&local)==1);
    /* a pinned host record is still a host record, though the old probe (a nonzero guest word) now answers yes for it */
    const u32 pin=n64c_guest_pin(&local);
    CHECK(pin && n64c_guest_word(&local)!=0 && n64c_record_is_host(&local)==1);
    n64c_guest_unpin(pin);
    n64c_host_record_release(&local);
    /* a queue is the layout its creating entry point made: the guest one by record, the host one by none, and a host queue
     * made where a guest one stood takes that record away */
    OSMesgQueue host_queue;
    memset(&host_queue, 0xA5, sizeof host_queue);
    OSMesg host_slots[2];
    n64c_guest_osCreateMesgQueue(queue_cells,queue_slots,2);
    CHECK(n64c_mesg_queue_is_guest(queue_cells) && !n64c_mesg_queue_is_guest(&host_queue) && !n64c_mesg_queue_is_guest(NULL));
    osCreateMesgQueue(&host_queue,host_slots,2);
    CHECK(!n64c_mesg_queue_is_guest(&host_queue));
    osCreateMesgQueue((OSMesgQueue *)queue_cells,host_slots,2);
    CHECK(!n64c_mesg_queue_is_guest(queue_cells));
    printf("guest_layout: %d checks\n",checks);
    return 0;
}
#else
int main(void) { return 0; }
#endif
