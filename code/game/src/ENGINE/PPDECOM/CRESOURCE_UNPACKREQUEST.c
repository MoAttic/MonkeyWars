#include "include_asm.h"

#include "COMMON/PACKEDMESHMATERIAL.H"
#include "TYPES.H"
#include "RENDER/CRESOURCE_UNPACKREQUEST.H"

extern s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed);
/* A resource request's dispatch callback: unpacks the loaded request, its second argument. */
void CResource_UnpackRequest(s32 argument, s32 request)
{
#if __SIZEOF_POINTER__ > 4
  Ppdecom_UnpackResource(GUEST_PTR(request, void **), 0);
#else
#line 11
  Ppdecom_UnpackResource(GUEST_PTR(request, void *), 0);
#endif
#line 12
}
