/** @file
  The start screen in the firmware's time: the logo and a bar on the panel, everything else out of sight.

  The firmware's log, its text console and the boot menu go on as before, into a second picture behind the first one in the display's
  own memory. When the kernel has not been entered after HIDE_SECONDS, that picture takes the panel, so a start that fails still shows
  what it said. The frame buffer the graphics output protocol names stays the panel's: that is what the kernel is given.

  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/FrameBufferBltLib.h>
#include <Library/FrameBufferHandoff.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/MemoryMapHelperLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>
#include <Protocol/GraphicsOutput.h>

#include "BootScreen.h"

#define PICTURE_BYTES  ((UINTN)BS_WIDTH * BS_HEIGHT * 4)
#define HIDDEN_OFFSET  ALIGN_VALUE (PICTURE_BYTES, SIZE_1MB)
#define TICK_MS        50
#define HIDE_SECONDS   45

STATIC struct bs_panel                  mPanel;
STATIC UINTN                            mPosition;
STATIC UINTN                            mTicks;
STATIC EFI_EVENT                        mTimer;
STATIC volatile FB_HANDOFF              *mHandoff;
STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL     *mGop;
STATIC EFI_GRAPHICS_OUTPUT_PROTOCOL_BLT mGopBlt;
STATIC FRAME_BUFFER_CONFIGURE           *mHidden;
STATIC VOID                             *mRegistration;

STATIC
EFI_STATUS
EFIAPI
HiddenBlt (
  IN EFI_GRAPHICS_OUTPUT_PROTOCOL       *This,
  IN EFI_GRAPHICS_OUTPUT_BLT_PIXEL      *BltBuffer   OPTIONAL,
  IN EFI_GRAPHICS_OUTPUT_BLT_OPERATION  BltOperation,
  IN UINTN                              SourceX,
  IN UINTN                              SourceY,
  IN UINTN                              DestinationX,
  IN UINTN                              DestinationY,
  IN UINTN                              Width,
  IN UINTN                              Height,
  IN UINTN                              Delta        OPTIONAL
  )
{
  EFI_STATUS  Status;
  EFI_TPL     Tpl;

  Tpl    = gBS->RaiseTPL (TPL_NOTIFY);
  Status = FrameBufferBlt (mHidden, BltBuffer, BltOperation, SourceX, SourceY, DestinationX, DestinationY, Width, Height, Delta);
  gBS->RestoreTPL (Tpl);
  return Status;
}

STATIC
VOID
EFIAPI
GopNotify (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL  *Gop;
  UINTN                         Size;

  if ((mGop != NULL) || EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop)) ||
      (Gop->Mode == NULL) || (Gop->Mode->Info == NULL) || (Gop->Mode->FrameBufferBase != (UINTN)mPanel.pixels))
  {
    return;
  }

  Size = 0;
  if (FrameBufferBltConfigure ((UINT8 *)(UINTN)mPanel.pixels + HIDDEN_OFFSET, Gop->Mode->Info, NULL, &Size) != RETURN_BUFFER_TOO_SMALL) {
    return;
  }
  mHidden = AllocatePool (Size);
  if (mHidden == NULL) {
    return;
  }
  if (RETURN_ERROR (FrameBufferBltConfigure ((UINT8 *)(UINTN)mPanel.pixels + HIDDEN_OFFSET, Gop->Mode->Info, mHidden, &Size))) {
    FreePool (mHidden);
    mHidden = NULL;
    return;
  }
  mGop     = Gop;
  mGopBlt  = Gop->Blt;
  Gop->Blt = HiddenBlt;
}

STATIC
VOID
EFIAPI
Tick (
  IN EFI_EVENT  Event,
  IN VOID       *Context
  )
{
  mPosition = bs_step (&mPanel, (UINT32)mPosition, BS_FIRMWARE, TICK_MS);
  if (++mTicks < HIDE_SECONDS * 1000 / TICK_MS) {
    return;
  }

  gBS->SetTimer (mTimer, TimerCancel, 0);
  CopyMem ((VOID *)(UINTN)mPanel.pixels, (UINT8 *)(UINTN)mPanel.pixels + HIDDEN_OFFSET, PICTURE_BYTES);
  mHandoff->Base = (UINTN)mPanel.pixels;
  if (mGop != NULL) {
    mGop->Blt = mGopBlt;
  }
}

EFI_STATUS
EFIAPI
BootScreenDxeEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_MEMORY_REGION_DESCRIPTOR  Region;

  ZeroMem (&Region, sizeof (Region));
  LocateMemoryRegionByName ("Display Reserved", &Region);
  if ((FixedPcdGet32 (PcdFrameBufferWidth) != BS_HEIGHT) || (FixedPcdGet32 (PcdFrameBufferHeight) != BS_WIDTH) ||
      (Region.Address == 0) || (Region.Length < HIDDEN_OFFSET + PICTURE_BYTES + FB_HANDOFF_OFFSET))
  {
    return EFI_UNSUPPORTED;
  }

  mPanel.pixels = (volatile unsigned *)(UINTN)Region.Address;
  mPanel.stride = BS_HEIGHT;

  // Without the timer the log would stay out of sight for good, so it comes first.
  if (EFI_ERROR (gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, Tick, NULL, &mTimer)) ||
      EFI_ERROR (gBS->SetTimer (mTimer, TimerPeriodic, EFI_TIMER_PERIOD_MILLISECONDS (TICK_MS))))
  {
    return EFI_UNSUPPORTED;
  }

  // What was logged so far moves along, then the log draws there (FrameBufferHandoff.h).
  CopyMem ((UINT8 *)(UINTN)mPanel.pixels + HIDDEN_OFFSET, (VOID *)(UINTN)mPanel.pixels, PICTURE_BYTES);
  mHandoff             = (volatile FB_HANDOFF *)(UINTN)(Region.Address + Region.Length - FB_HANDOFF_OFFSET);
  mHandoff->Base       = Region.Address + HIDDEN_OFFSET;
  mHandoff->Width      = BS_HEIGHT;
  mHandoff->Height     = BS_WIDTH;
  mHandoff->PitchBytes = BS_HEIGHT * 4;
  MemoryFence ();
  mHandoff->Magic = FB_HANDOFF_MAGIC;
  MemoryFence ();

  bs_draw (&mPanel);
  EfiCreateProtocolNotifyEvent (&gEfiGraphicsOutputProtocolGuid, TPL_CALLBACK, GopNotify, NULL, &mRegistration);
  return EFI_SUCCESS;
}
