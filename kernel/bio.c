// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 17

struct bucket {
  struct spinlock lock;
  struct buf *head;
};

struct {
  struct spinlock lock;
  struct buf buf[NBUF];
  struct bucket bucket[NBUCKET];
} bcache;

static uint
hash(uint blockno)
{
  return blockno % NBUCKET;
}

static void
remove_from_bucket(struct buf *b)
{
  uint index = hash(b->blockno);
  struct buf **pp = &bcache.bucket[index].head;

  while(*pp != b)
    pp = &(*pp)->next;
  *pp = b->next;
}

// bcache.lock serializes cache misses.  This helper returns with the
// selected buffer's old bucket locked (or with no bucket locked for a
// never-used buffer), so its refcnt cannot change before reassignment.
static struct buf*
find_unused_buffer(int *oldindex)
{
  struct buf *b;

  for(b = bcache.buf; b < bcache.buf + NBUF; b++) {
    if(b->dev == (uint)-1) {
      *oldindex = -1;
      return b;
    }
  }

  for(int i = 0; i < NBUCKET; i++) {
    acquire(&bcache.bucket[i].lock);
    for(b = bcache.bucket[i].head; b != 0; b = b->next) {
      if(b->refcnt == 0) {
        *oldindex = i;
        return b;
      }
    }
    release(&bcache.bucket[i].lock);
  }

  return 0;
}

void
binit(void)
{
  struct buf *b;

  initlock(&bcache.lock, "bcache");
  for(int i = 0; i < NBUCKET; i++) {
    initlock(&bcache.bucket[i].lock, "bcache.bucket");
    bcache.bucket[i].head = 0;
  }

  for(b = bcache.buf; b < bcache.buf+NBUF; b++){
    b->dev = (uint)-1;
    b->next = 0;
    initsleeplock(&b->lock, "buffer");
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;
  uint index = hash(blockno);

  acquire(&bcache.bucket[index].lock);
  for(b = bcache.bucket[index].head; b != 0; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.bucket[index].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.bucket[index].lock);

  // Serialize only cache misses.  Do not hold every bucket lock: doing so
  // would make unrelated cache hits contend with eviction.
  acquire(&bcache.lock);
  acquire(&bcache.bucket[index].lock);
  for(b = bcache.bucket[index].head; b != 0; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;
      release(&bcache.bucket[index].lock);
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  release(&bcache.bucket[index].lock);

  int oldindex;
  struct buf *victim = find_unused_buffer(&oldindex);
  if(victim == 0)
    panic("bget: no buffers");

  if(oldindex != (int)index)
    acquire(&bcache.bucket[index].lock);
  if(oldindex >= 0)
    remove_from_bucket(victim);
  victim->dev = dev;
  victim->blockno = blockno;
  victim->valid = 0;
  victim->refcnt = 1;
  victim->next = bcache.bucket[index].head;
  bcache.bucket[index].head = victim;

  if(oldindex != (int)index)
    release(&bcache.bucket[index].lock);
  if(oldindex >= 0)
    release(&bcache.bucket[oldindex].lock);
  release(&bcache.lock);
  acquiresleep(&victim->lock);
  return victim;
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  acquire(&bcache.bucket[hash(b->blockno)].lock);
  b->refcnt--;
  release(&bcache.bucket[hash(b->blockno)].lock);
}

void
bpin(struct buf *b) {
  acquire(&bcache.bucket[hash(b->blockno)].lock);
  b->refcnt++;
  release(&bcache.bucket[hash(b->blockno)].lock);
}

void
bunpin(struct buf *b) {
  acquire(&bcache.bucket[hash(b->blockno)].lock);
  b->refcnt--;
  release(&bcache.bucket[hash(b->blockno)].lock);
}
