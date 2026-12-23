#include <efi.h>
#include <efilib.h>

static EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
static UINTN sw, sh;

static EFI_GRAPHICS_OUTPUT_BLT_PIXEL col(UINT8 r, UINT8 g, UINT8 b) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL c = {b,g,r,0};
    return c;
}

static void rect(INTN x, INTN y, INTN w, INTN h, EFI_GRAPHICS_OUTPUT_BLT_PIXEL c) {
    if (x < 0) {w += x; x = 0;}
    if (y < 0) {h += y; y = 0;}
    if (x >= (INTN)sw || y >= (INTN)sh) return;
    if (x+w > (INTN)sw) w = (INTN)sw-x;
    if (y+h > (INTN)sh) h = (INTN)sh-y;
    if (w<=0 || h<=0) return;
    uefi_call_wrapper(gop->Blt,10,gop,&c,EfiBltVideoFill,0,0,
                      (UINTN)x,(UINTN)y,(UINTN)w,(UINTN)h,0);
}

static INTN isqrt(INTN n) {
    INTN x=0;
    while ((x+1)*(x+1)<=n) x++;
    return x;
}

static void round_rect(INTN x, INTN y, INTN w, INTN h, INTN radius,
                       EFI_GRAPHICS_OUTPUT_BLT_PIXEL c) {
    if (radius<=0) {rect(x,y,w,h,c); return;}
    if (radius>w/2) radius=w/2;
    if (radius>h/2) radius=h/2;
    if (radius>12) radius=12;
    rect(x+radius,y,w-2*radius,h,c);
    rect(x,y+radius,w,h-2*radius,c);
    for (INTN row=0; row<radius; row++) {
        INTN offset=radius-isqrt(radius*radius-(radius-row)*(radius-row));
        INTN span=w-2*offset;
        rect(x+offset,y+row,span,1,c);
        rect(x+offset,y+h-1-row,span,1,c);
    }
}

static void draw_background(void) {
    rect(0,0,(INTN)sw,(INTN)sh,col(20,22,28));
}

static void draw_mint_icon(INTN x, INTN y, INTN size) {
    INTN radius=size/5;
    round_rect(x,y,size,size,radius,col(244,246,248));
    round_rect(x+3,y+3,size-6,size-6,radius-2,col(110,194,68));
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL white=col(255,255,255);
    INTN stroke=size/9;
    if (stroke<2) stroke=2;
    rect(x+size/4,y+size/3,stroke,size/2,white);
    rect(x+size/4,y+size/3,size/2,stroke,white);
    rect(x+size/2,y+size/3,stroke,size/2,white);
    rect(x+size/2,y+size/3,size/4,stroke,white);
    rect(x+3*size/4-stroke,y+size/3,stroke,size/2,white);
}

static void draw_windows_icon(INTN x, INTN y, INTN size) {
    INTN gap=size/12;
    INTN pane=(size-gap)/2;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL blue=col(0,164,235);
    rect(x,y,pane,pane,blue);
    rect(x+pane+gap,y,pane,pane,blue);
    rect(x,y+pane+gap,pane,pane,blue);
    rect(x+pane+gap,y+pane+gap,pane,pane,blue);
}

static void draw(UINTN selected, UINTN seconds, BOOLEAN paused, BOOLEAN complete) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL card=col(43,46,54);
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL white=col(244,246,249);
    INTN size=(INTN)sh*36/100;
    if (size>360) size=360;
    if (size<100) size=100;
    INTN gap=size/3;
    if (2*size+gap>(INTN)sw-32) {
        size=((INTN)sw-32)*3/7;
        gap=size/3;
    }
    INTN total=2*size+gap;
    INTN left=((INTN)sw-total)/2;
    INTN top=(INTN)sh*27/100;
    INTN radius=size/6;
    INTN icon=size*42/100;

    draw_background();
    for (UINTN i=0; i<2; i++) {
        INTN x=left+(INTN)i*(size+gap);
        BOOLEAN active=selected==i;
        EFI_GRAPHICS_OUTPUT_BLT_PIXEL border=active ? white : col(74,78,87);
        INTN thickness=active ? 3 : 1;
        round_rect(x+3,top+5,size,size,radius,col(15,17,21));
        round_rect(x,top,size,size,radius,border);
        round_rect(x+thickness,top+thickness,size-2*thickness,size-2*thickness,
                   radius-thickness,card);

        INTN icon_x=x+(size-icon)/2;
        INTN icon_y=top+size*20/100;
        if (i==0) draw_mint_icon(icon_x,icon_y,icon);
        else draw_windows_icon(icon_x,icon_y,icon);
    }

    INTN dot_size=sh/38;
    if (dot_size<7) dot_size=7;
    if (dot_size>12) dot_size=12;
    INTN dot_gap=dot_size*3/2;
    INTN dots_left=(INTN)sw/2-dot_gap;
    INTN dots_y=top+size+(INTN)sh*8/100;
    for (UINTN i=0; i<3; i++)
        round_rect(dots_left+(INTN)i*dot_gap,dots_y,dot_size,dot_size,dot_size/2,
                   i==selected ? white : col(78,82,91));

    INTN bar_y=dots_y+(INTN)sh*8/100;
    INTN elapsed=complete ? total : total*(10-(INTN)seconds)/10;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL bar=paused ? col(110,194,68) : white;
    rect(left,bar_y,total,5,col(63,69,80));
    rect(left,bar_y,elapsed,5,bar);
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st) {
    InitializeLib(image,st);
    EFI_STATUS status=uefi_call_wrapper(BS->LocateProtocol,3,&gEfiGraphicsOutputProtocolGuid,
                                        NULL,(VOID**)&gop);
    if(EFI_ERROR(status)) { Print(L"Graphics Output Protocol unavailable.\n"); return status; }
    sw=gop->Mode->Info->HorizontalResolution;
    sh=gop->Mode->Info->VerticalResolution;
    uefi_call_wrapper(ST->ConOut->EnableCursor,2,ST->ConOut,FALSE);
    EFI_EVENT timer;
    status=uefi_call_wrapper(BS->CreateEvent,5,EVT_TIMER,TPL_CALLBACK,NULL,NULL,&timer);
    if(EFI_ERROR(status)) return status;
    status=uefi_call_wrapper(BS->SetTimer,3,timer,TimerPeriodic,10000000);
    if(EFI_ERROR(status)) {
        uefi_call_wrapper(BS->CloseEvent,1,timer);
        return status;
    }
    UINTN selected=0, seconds=10;
    BOOLEAN paused=FALSE, complete=FALSE;
    EFI_EVENT events[2]={ST->ConIn->WaitForKey,timer};
    draw(selected,seconds,paused,complete);
    while(TRUE) {
        UINTN idx=0;
        status=uefi_call_wrapper(BS->WaitForEvent,3,2,events,&idx);
        if(EFI_ERROR(status)) break;
        if(idx==1) {
            if(!paused && seconds>0) {
                seconds--;
                if(seconds==0) {paused=TRUE; complete=TRUE;}
                draw(selected,seconds,paused,complete);
            }
        } else {
            EFI_INPUT_KEY key;
            if(EFI_ERROR(uefi_call_wrapper(ST->ConIn->ReadKeyStroke,2,ST->ConIn,&key))) continue;
            if(key.ScanCode==SCAN_LEFT || key.ScanCode==SCAN_RIGHT) {
                selected=1-selected;
                paused=TRUE;
            } else if(key.UnicodeChar==CHAR_CARRIAGE_RETURN) break;
            else if(key.ScanCode==SCAN_ESC) {
                paused=TRUE;
                complete=FALSE;
                seconds=10;
            }
            draw(selected,seconds,paused,complete);
        }
    }
    uefi_call_wrapper(BS->CloseEvent,1,timer);
    uefi_call_wrapper(ST->ConOut->ClearScreen,1,ST->ConOut);
    Print(L"MinimalBoot DEMO: selected %s.\n",selected==0?L"Linux Mint":L"Windows 8.1");
    Print(L"No operating system was launched.\n");
    return status;
}
