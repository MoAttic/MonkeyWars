#include "include_asm.h"

#include "COMMON/PACKEDMESHMATERIAL.H"
#include "TYPES.H"
#include "RENDER/CRESOURCE_UNPACKREQUEST.H"

extern s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed);
/* A resource request's dispatch callback: unpacks the loaded request, its second argument. */
void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest)
{
    void **request = (void **)loadRequest;
  (void)argument;
  Ppdecom_UnpackResource(request, 0);
#line 12
}
