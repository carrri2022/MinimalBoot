#include <efi.h>
#include <efilib.h>

static EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
static UINTN sw, sh;

static const char glyph_chars[] = " ABCDEGILMNOPRSTUWXYZ0123456789.-";
static const UINT8 glyphs[][7] = {
    {0,0,0,0,0,0,0},
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {14,17,16,23,17,17,15},
    {31,4,4,4,4,4,31}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,25,21,19,19,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {30,17,17,17,21,18,29}, {15,16,16,14,1,1,30},
    {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
    {0,0,0,0,0,12,12}, {0,0,0,31,0,0,0}
};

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
    uefi_call_wrapper(gop->Blt, 10, gop, &c, EfiBltVideoFill, 0,0,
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
    rect(x+radius,y,w-2*radius,h,c);
    rect(x,y+radius,w,h-2*radius,c);
    for (INTN row=0; row<radius; row++) {
        INTN offset=radius-isqrt(radius*radius-(radius-row)*(radius-row));
        INTN span=w-2*offset;
        rect(x+offset,y+row,span,1,c);
        rect(x+offset,y+h-1-row,span,1,c);
    }
}

static UINT8 glyph_row(char c, UINTN row) {
    if (c>='a' && c<='z') c-=('a'-'A');
    for (UINTN i=0; i<sizeof(glyph_chars)-1; i++)
        if (glyph_chars[i]==c) return glyphs[i][row];
    return 0;
}

static INTN text_width(const char *text, INTN scale) {
    UINTN length=0;
    while (text[length]) length++;
    return length ? (INTN)(length*6-1)*scale : 0;
}

static void draw_text(INTN x, INTN y, INTN scale_x, INTN scale_y, const char *text,
                      EFI_GRAPHICS_OUTPUT_BLT_PIXEL color) {
    for (UINTN i=0; text[i]; i++) {
        for (UINTN row=0; row<7; row++) {
            UINT8 bits=glyph_row(text[i],row);
            for (UINTN pixel=0; pixel<5;) {
                if (!(bits & (1<<(4-pixel)))) {pixel++; continue;}
                UINTN start=pixel++;
                while (pixel<5 && (bits & (1<<(4-pixel)))) pixel++;
                rect(x+(INTN)i*6*scale_x+(INTN)start*scale_x,
                     y+(INTN)row*scale_y,(INTN)(pixel-start)*scale_x,scale_y,color);
            }
        }
    }
}

static void draw_centered_text(INTN y, INTN scale_x, INTN scale_y, const char *text,
                               EFI_GRAPHICS_OUTPUT_BLT_PIXEL color) {
    draw_text(((INTN)sw-text_width(text,scale_x))/2,y,scale_x,scale_y,text,color);
}

static void draw_background(void) {
    INTN band=sh/48;
    if (band<1) band=1;
    for (INTN y=0; y<(INTN)sh; y+=band) {
        INTN distance=y+band/2-(INTN)sh/2;
        if (distance<0) distance=-distance;
        INTN shade=29-(distance*9/((INTN)sh/2+1));
        rect(0,y,(INTN)sw,band,col((UINT8)shade,(UINT8)(shade+1),(UINT8)(shade+4)));
    }
}

static void draw_mint_icon(INTN x, INTN y, INTN size) {
    INTN radius=size/5;
    round_rect(x,y,size,size,radius,col(244,246,248));
    round_rect(x+3,y+3,size-6,size-6,radius-2,col(110,194,68));
    INTN scale=size/10;
    if (scale<2) scale=2;
    draw_text(x+(size-5*scale)/2,y+(size-7*scale)/2,scale,scale,"M",col(255,255,255));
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

static void draw_countdown(UINTN selected, UINTN seconds, BOOLEAN paused,
                           INTN y, INTN scale_x, INTN scale_y) {
    char text[64];
    const char *prefix;
    const char *suffix;
    UINTN i=0, j=0;
    if (paused) {
        draw_centered_text(y,scale_x,scale_y,"AUTOSTART PAUSED",col(216,219,224));
        return;
    }
    prefix=selected==0 ? "BOOTING LINUX MINT IN " : "BOOTING WINDOWS 8.1 IN ";
    suffix=seconds==1 ? " SECOND..." : " SECONDS...";
    while (prefix[j]) text[i++]=prefix[j++];
    if (seconds>=10) text[i++]=(char)('0'+seconds/10);
    text[i++]=(char)('0'+seconds%10);
    j=0;
    while (suffix[j]) text[i++]=suffix[j++];
    text[i]=0;
    draw_centered_text(y,scale_x,scale_y,text,col(216,219,224));
}

static void draw(UINTN selected, UINTN seconds, BOOLEAN paused) {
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
    INTN text_scale_x=size/110;
    if (text_scale_x<1) text_scale_x=1;
    INTN text_scale_y=(size+67)/68;
    if (text_scale_y<2) text_scale_y=2;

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

        draw_text(x+(size-text_width(i==0 ? "LINUX MINT" : "WINDOWS 8.1",
                                     text_scale_x))/2,
                  top+size*74/100,text_scale_x,text_scale_y,
                  i==0 ? "LINUX MINT" : "WINDOWS 8.1",white);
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
    draw_countdown(selected,seconds,paused,dots_y+(INTN)sh*8/100,
                   text_scale_x,text_scale_y);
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
    uefi_call_wrapper(BS->SetTimer,3,timer,TimerPeriodic,10000000);
    UINTN selected=0, seconds=10;
    BOOLEAN paused=FALSE;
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
            if(key.ScanCode==SCAN_LEFT || key.ScanCode==SCAN_RIGHT) {
                selected=1-selected;
                paused=TRUE;
            } else if(key.UnicodeChar==CHAR_CARRIAGE_RETURN) break;
            else if(key.ScanCode==SCAN_ESC) {paused=TRUE; seconds=10;}
            draw(selected,seconds,paused);
        }
    }
    uefi_call_wrapper(BS->CloseEvent,1,timer);
    uefi_call_wrapper(ST->ConOut->ClearScreen,1,ST->ConOut);
    Print(L"MinimalBoot DEMO: selected %s.\n",selected==0?L"Linux Mint":L"Windows 8.1");
    Print(L"No operating system was launched. Press any key to exit.\n");
    EFI_INPUT_KEY key;
    while(EFI_ERROR(uefi_call_wrapper(ST->ConIn->ReadKeyStroke,2,ST->ConIn,&key)))
        uefi_call_wrapper(BS->Stall,1,50000);
    return EFI_SUCCESS;
}
