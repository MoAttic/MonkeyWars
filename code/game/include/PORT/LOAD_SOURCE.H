#ifndef PORT_LOAD_SOURCE_H
#define PORT_LOAD_SOURCE_H
/**
 * @module Resource source reads, load jobs and the completion queue of the resource cache.
 *
 * The cache asks for a span of the base asset image by its source offset. A direct request reads on the caller. An
 * asynchronous request runs as one Sys_Jobs job and its completion is handled on the simulation thread by
 * Cache_PumpLoads, so the heap, the request lists and every decoder stay on one thread.
 */
#include <stdint.h>

#include "COMMON/MANAGER.H"
#include "TYPES.H"

/**
 * A resource decoder. The request names it in its tag and its numeric argument in its owner.
 * @param argument Decoder context or numeric bank id taken from the request owner.
 * @param request Load request whose node holds the bytes to decode.
 */
typedef void (*CacheDecodeFn)(uintptr_t argument, ResourceLoadRequest *request);

/**
 * Reads bytes of the base asset image into memory. Defined by the pack plugin in code/assets.
 * @param source Offset of the first byte in the base asset image.
 * @param bytes Number of bytes to read.
 * @param destination Buffer of at least bytes bytes.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
extern int Pack_ReadSource(uint32_t source, uint32_t bytes, void *destination);

/**
 * Locates one section of a pack in the base asset image. Defined by the pack plugin in code/assets.
 * @param directory Pack directory the section belongs to.
 * @param bankOffset Offset of the bank inside the pack.
 * @param sectionIndex Section number inside the pack.
 * @param sectionSizeOut Receives the section size in bytes.
 * @return Source offset of the section for Cache_RequestResource.
 */
extern s32 Pack_LocateSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

/**
 * Binds the load queue to the shared worker pool. Called once from G_Init.
 * @return MOTECH_OK on success or MOTECH_ERR_CONTRACT when the pool is absent.
 */
extern int Cache_LoadStart(void);

/**
 * Waits for every running load job, handles every completion and releases the queue. Called once from G_Shutdown.
 */
extern void Cache_LoadStop(void);

/**
 * Reads a span of the base asset image on the calling thread. A failed read is fatal and never returns a partial span.
 * @param source Offset of the first byte in the base asset image.
 * @param bytes Number of bytes to read.
 * @param destination Buffer of at least bytes bytes.
 */
extern void Cache_ReadSource(uint32_t source, uint32_t bytes, void *destination);

/**
 * Starts the read of a span as one Sys_Jobs job. The request completes in Cache_PumpLoads on the simulation thread.
 * @param source Offset of the first byte in the base asset image.
 * @param bytes Number of bytes to read.
 * @param destination Buffer of at least bytes bytes that stays valid until the completion.
 * @param request Load request that receives the completion.
 */
extern void Cache_ReadSourceAsync(uint32_t source, uint32_t bytes, void *destination, ResourceLoadRequest *request);

/**
 * Queues one completion message for the simulation thread. A value below 2 is a resource slot release, any other value
 * is a load request pointer.
 * @param message Slot release number or load request pointer.
 */
extern void Cache_PostCompletion(uintptr_t message);

/**
 * Runs the decoder of a request on the calling thread.
 * @param request Load request whose tag holds a CacheDecodeFn.
 */
extern void Cache_RunDecoder(ResourceLoadRequest *request);

/**
 * Handles every finished read and every queued completion message on the simulation thread.
 */
extern void Cache_PumpLoads(void);

/**
 * Blocks until every started read has finished and its completion is handled.
 */
extern void Cache_WaitForResourceLoads(void);

#endif
