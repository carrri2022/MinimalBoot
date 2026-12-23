#include <efi.h>
#include <efilib.h>

static EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
static UINTN sw, sh;
static EFI_GRAPHICS_OUTPUT_BLT_PIXEL col(UINT8 r, UINT8 g, UINT8 b) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL c = {b,g,r,0}; return c;
}
static void rect(INTN x, INTN y, INTN w, INTN h, EFI_GRAPHICS_OUTPUT_BLT_PIXEL c) {
    if (x < 0) {w += x; x = 0;} if (y < 0) {h += y; y = 0;}
    if (x >= (INTN)sw || y >= (INTN)sh) return;
    if (x+w > (INTN)sw) w = (INTN)sw-x;
    if (y+h > (INTN)sh) h = (INTN)sh-y;
    if (w<=0 || h<=0) return;
    uefi_call_wrapper(gop->Blt, 10, gop, &c, EfiBltVideoFill, 0,0,(UINTN)x,(UINTN)y,(UINTN)w,(UINTN)h,0);
}
static void frame(INTN x, INTN y, INTN w, INTN h, INTN t, EFI_GRAPHICS_OUTPUT_BLT_PIXEL c) {
    rect(x,y,w,t,c); rect(x,y+h-t,w,t,c); rect(x,y,t,h,c); rect(x+w-t,y,t,h,c);
}
static void draw(UINTN selected, UINTN seconds, BOOLEAN paused) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL bg=col(18,21,28), card=col(39,44,54), white=col(238,240,245);
    INTN size=(INTN)(sh/3); if(size>260)size=260; if(size<105)size=105;
    INTN gap=size/5, total=2*size+gap, left=((INTN)sw-total)/2, top=((INTN)sh-size)/2;
    rect(0,0,(INTN)sw,(INTN)sh,bg);
    for (UINTN i=0;i<2;i++) {
        INTN x=left+(INTN)i*(size+gap);
        rect(x,top,size,size,card);
        frame(x,top,size,size,selected==i?5:2,selected==i?white:col(75,81,94));
        if(i==0) {
            INTN a=size/3, cx=x+size/2, cy=top+size/2;
            rect(cx-a/2,cy-a/2,a,a,col(110,194,68));
            frame(cx-a/2+6,cy-a/2+6,a-12,a-12,3,white);
        } else {
            INTN a=size/3, cx=x+size/2, cy=top+size/2, p=a/2-2;
            EFI_GRAPHICS_OUTPUT_BLT_PIXEL blue=col(28,160,231);
            rect(cx-a/2,cy-a/2,p,p,blue); rect(cx+2,cy-a/2,p,p,blue);
            rect(cx-a/2,cy+2,p,p,blue); rect(cx+2,cy+2,p,p,blue);
        }
    }
    // UEFI text console is intentionally disabled over GOP graphics.
    // The two icons are abstract placeholders; labels will be bitmap-rendered in v2.
    // Countdown indicator: ten blocks below the cards.
    INTN barw=total, by=top+size+size/5;
    rect(left,by,barw,5,col(63,69,80));
    if (!paused) rect(left,by,(barw*(INTN)seconds)/10,5,col(220,225,233));
    else rect(left,by,barw,5,col(110,194,68));
}
EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st) {
    InitializeLib(image,st);
    EFI_STATUS status=uefi_call_wrapper(BS->LocateProtocol,3,&gEfiGraphicsOutputProtocolGuid,NULL,(VOID**)&gop);
    if(EFI_ERROR(status)) { Print(L"Graphics Output Protocol unavailable.\n"); return status; }
    sw=gop->Mode->Info->HorizontalResolution; sh=gop->Mode->Info->VerticalResolution;
    uefi_call_wrapper(ST->ConOut->EnableCursor,2,ST->ConOut,FALSE);
    EFI_EVENT timer;
    status=uefi_call_wrapper(BS->CreateEvent,5,EVT_TIMER, TPL_CALLBACK,NULL,NULL,&timer);
    if(EFI_ERROR(status)) return status;
    uefi_call_wrapper(BS->SetTimer,3,timer,TimerPeriodic,10000000); // 1 second
    UINTN selected=0, seconds=10; BOOLEAN paused=FALSE;
    EFI_EVENT events[2]={ST->ConIn->WaitForKey,timer};
    draw(selected,seconds,paused);
    while(TRUE) {
        UINTN idx=0;
        status=uefi_call_wrapper(BS->WaitForEvent,3,2,events,&idx);
        if(EFI_ERROR(status)) break;
        if(idx==1) {
            if(!paused && seconds>0) {seconds--; draw(selected,seconds,paused);}
            if(!paused && seconds==0) break;
        } else {
            EFI_INPUT_KEY key;
            if(EFI_ERROR(uefi_call_wrapper(ST->ConIn->ReadKeyStroke,2,ST->ConIn,&key))) continue;
            if(key.ScanCode==SCAN_LEFT || key.ScanCode==SCAN_RIGHT) {selected=1-selected; paused=TRUE;}
            else if(key.UnicodeChar==CHAR_CARRIAGE_RETURN) break;
            else if(key.ScanCode==SCAN_ESC) {paused=TRUE; seconds=10;}
            draw(selected,seconds,paused);
        }
    }
    uefi_call_wrapper(BS->CloseEvent,1,timer);
    uefi_call_wrapper(ST->ConOut->ClearScreen,1,ST->ConOut);
    Print(L"MinimalBoot DEMO: selected %s.\n",selected==0?L"Linux Mint":L"Windows 8.1");
    Print(L"No bootloader was launched. Press any key to exit.\n");
    EFI_INPUT_KEY key;
    while(EFI_ERROR(uefi_call_wrapper(ST->ConIn->ReadKeyStroke,2,ST->ConIn,&key))) {uefi_call_wrapper(BS->Stall,1,50000);}
    return EFI_SUCCESS;
}
