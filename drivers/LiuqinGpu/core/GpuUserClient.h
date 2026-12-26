/* SPDX-License-Identifier: MIT */
#ifndef GPU_USER_CLIENT_H
#define GPU_USER_CLIENT_H
#include "GpuDevice.h"
class IOService;
class IOUserClient;
class OSDictionary;

/* Starts the device with IOKit's side of the services (surfaces, mappings) and lets programs open it through the accelerator, which the
 * caller registers after this. */
IOReturn GpuPublish(GpuDevice *,GpuDeviceConfig,IOService *accelerator);
/* The device once it is published. */
GpuDevice *GpuPublished();
/* IOService::newUserClient of the accelerator, for the connections of GpuOpenType. */
IOReturn GpuNewUserClient(IOService *provider,task_t,void *security,uint32_t type,OSDictionary *properties,IOUserClient **);
#endif
