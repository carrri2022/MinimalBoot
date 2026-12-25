#include <efi.h>
#include <efilib.h>

/* GOP framebuffer state shared by the drawing helpers. */
static EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
static UINTN sw, sh;
static EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pixels;

/* Shim requires SBAT metadata on second-stage EFI applications. */
static const char sbat[] __attribute__((section(".sbat"), used)) =
    "sbat,1,SBAT Version,sbat,1,https://github.com/rhboot/shim/blob/main/SBAT.md\n"
    "minimalboot,1,MinimalBoot,MinimalBoot,1,https://github.com/carrri2022/MinimalBoot\n";

static const char glyph_chars[] =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.!-";
/* Each glyph is seven 5-bit rows; glyph_chars[i] maps to glyphs[i]. */
static const UINT8 glyphs[][7] = {
    {0,0,0,0,0,0,0},
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14}, {7,2,2,2,2,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,25,21,19,19,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
    {0,0,14,1,15,17,15}, {16,16,30,17,17,17,30},
    {0,0,14,16,16,17,14}, {1,1,15,17,17,17,15},
    {0,0,14,17,31,16,14}, {6,9,8,28,8,8,8},
    {0,15,17,17,15,1,14}, {16,16,30,17,17,17,17},
    {4,0,12,4,4,4,14}, {2,0,6,2,2,18,12},
    {16,16,18,20,24,20,18}, {12,4,4,4,4,4,14},
    {0,0,26,21,21,21,21}, {0,0,30,17,17,17,17},
    {0,0,14,17,17,17,14}, {0,30,17,17,30,16,16},
    {0,15,17,17,15,1,1}, {0,0,22,25,16,16,16},
    {0,15,16,14,1,30,0}, {8,8,28,8,8,9,6},
    {0,0,17,17,17,19,13}, {0,0,17,17,17,10,4},
    {0,0,17,17,21,21,10}, {0,0,17,10,4,10,17},
    {0,17,17,17,15,1,14}, {0,0,31,2,4,8,31},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
    {0,0,0,0,0,12,12}, {0,0,0,31,0,0,0},
    {0,0,0,0,0,0,31}
};

/* GOP stores color channels in BGR byte order, despite this RGB interface. */
static EFI_GRAPHICS_OUTPUT_BLT_PIXEL col(UINT8 r, UINT8 g, UINT8 b) {
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL c = {b,g,r,0};
    return c;
}

/* Clip rectangles against the framebuffer before filling their pixels. */
static void rect(INTN x, INTN y, INTN w, INTN h, EFI_GRAPHICS_OUTPUT_BLT_PIXEL c) {
    if (x < 0) {w += x; x = 0;}
    if (y < 0) {h += y; y = 0;}
    if (x >= (INTN)sw || y >= (INTN)sh) return;
    if (x+w > (INTN)sw) w = (INTN)sw-x;
    if (y+h > (INTN)sh) h = (INTN)sh-y;
    if (w<=0 || h<=0) return;
    for (INTN row=0; row<h; row++) {
        UINTN offset=((UINTN)y+(UINTN)row)*sw+(UINTN)x;
        for (INTN column=0; column<w; column++)
            pixels[offset+(UINTN)column]=c;
    }
}

/* Integer square root keeps rounded-corner drawing independent of libm. */
static INTN isqrt(INTN n) {
    INTN x=0;
    while ((x+1)*(x+1)<=n) x++;
    return x;
}

/* Build a rounded rectangle from clipped rectangles and corner scanlines. */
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

/* Return one row of a glyph, or a blank row for unsupported characters. */
static UINT8 glyph_row(char c, UINTN row) {
    for (UINTN i=0; i<sizeof(glyph_chars)-1; i++)
        if (glyph_chars[i]==c) return glyphs[i][row];
    return 0;
}

/* Text uses six columns per character: five for the glyph and one for spacing. */
static INTN text_width(const char *text, INTN scale) {
    UINTN length=0;
    while (text[length]) length++;
    return length ? (INTN)(length*6-1)*scale : 0;
}

static void draw_text(INTN x, INTN y, INTN scale, const char *text,
                      EFI_GRAPHICS_OUTPUT_BLT_PIXEL color) {
    for (UINTN i=0; text[i]; i++) {
        for (UINTN row=0; row<7; row++) {
            UINT8 bits=glyph_row(text[i],row);
            for (UINTN pixel=0; pixel<5; pixel++)
                if (bits & (1<<(4-pixel)))
                    rect(x+(INTN)i*6*scale+(INTN)pixel*scale,
                         y+(INTN)row*scale,scale,scale,color);
        }
    }
}

/* The UI uses a compact built-in bitmap font, avoiding filesystem assets. */
/* Center a string horizontally using the current display width. */
static void draw_centered_text(INTN y, INTN scale, const char *text,
                               EFI_GRAPHICS_OUTPUT_BLT_PIXEL color) {
    draw_text(((INTN)sw-text_width(text,scale))/2,y,scale,text,color);
}

/* Fill the framebuffer with a subtle radial dark-gray gradient. */
static void draw_background(void) {
    for (UINTN y=0; y<sh; y++) {
        INTN dy=(INTN)y-(INTN)sh/2;
        if(dy<0) dy=-dy;
        UINT8 shade=(UINT8)(29-dy*7/((INTN)sh/2+1));
        for (UINTN x=0; x<sw; x++) {
            INTN dx=(INTN)x-(INTN)sw/2;
            if(dx<0) dx=-dx;
            UINTN offset=y*sw+x;
            INTN pixel_shade=(INTN)shade-(INTN)(dx*7/((INTN)sw/2+1));
            if(pixel_shade<14) pixel_shade=14;
            pixels[offset]=col((UINT8)pixel_shade,(UINT8)(pixel_shade+1),
                               (UINT8)(pixel_shade+5));
        }
    }
}

/* The Mint and Windows icons are drawn from simple framebuffer primitives. */
/* Draw the current Linux Mint mark using the same font as the labels. */
static void draw_mint_icon(INTN x, INTN y, INTN size) {
    INTN radius=size/5;
    round_rect(x,y,size,size,radius,col(244,246,248));
    round_rect(x+3,y+3,size-6,size-6,radius-2,col(110,194,68));
    INTN scale=size/12;
    if(scale<1) scale=1;
    draw_text(x+(size-text_width("m",scale))/2,
              y+(size-7*scale)/2,scale,"m",col(255,255,255));
}

/* Draw the Windows mark as four equally sized blue panes. */
static void draw_windows_icon(INTN x, INTN y, INTN size) {
    INTN gap=size/12;
    INTN pane=(size-gap)/2;
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL blue=col(0,164,235);
    rect(x,y,pane,pane,blue);
    rect(x+pane+gap,y,pane,pane,blue);
    rect(x,y+pane+gap,pane,pane,blue);
    rect(x+pane+gap,y+pane+gap,pane,pane,blue);
}

/* Redraw the complete selector, including selection, status, and countdown. */
static EFI_STATUS draw(UINTN selected, UINTN seconds, BOOLEAN paused, BOOLEAN complete,
                       EFI_STATUS boot_status) {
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
    INTN text_scale=size/115;
    if(text_scale<1) text_scale=1;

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
        const char *label=i==0 ? "Linux Mint" : "Windows 8.1";
        draw_text(x+(size-text_width(label,text_scale))/2,
                  top+size*75/100,text_scale,label,white);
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

    INTN text_y=dots_y+(INTN)sh*8/100;
    char countdown[64];
    const char *status;
    if(EFI_ERROR(boot_status))
        status=boot_status==EFI_SECURITY_VIOLATION ? "Secure Boot blocked loader" :
               boot_status==EFI_NOT_FOUND ? "OS loader not found" :
               "Boot failed. Press Enter";
    else if(complete) status=selected==0 ? "Starting Linux Mint..." : "Starting Windows 8.1...";
    else if(paused) status="Autostart paused";
    else status=selected==0 ? "Booting Linux Mint in " : "Booting Windows 8.1 in ";
    UINTN cursor=0;
    while(status[cursor] && cursor<sizeof(countdown)-16) {
        countdown[cursor]=status[cursor];
        cursor++;
    }
    if(!paused && !complete) {
        if(seconds>=10) countdown[cursor++]=(char)('0'+seconds/10);
        countdown[cursor++]=(char)('0'+seconds%10);
        const char *suffix=seconds==1 ? " second..." : " seconds...";
        for(UINTN i=0; suffix[i] && cursor<sizeof(countdown)-1; i++)
            countdown[cursor++]=suffix[i];
    }
    countdown[cursor]=0;
    while(text_scale>1 && text_width(countdown,text_scale)>(INTN)sw-32)
        text_scale--;
    draw_centered_text(text_y,text_scale,countdown,col(216,219,224));
    return uefi_call_wrapper(gop->Blt,10,gop,pixels,EfiBltBufferToVideo,
                             0,0,0,0,sw,sh,sw*sizeof(*pixels));
}

static EFI_STATUS start_selected_image(EFI_HANDLE image, UINTN selected) {
    /* Keep this order aligned with the two cards and selection indices in draw(). */
    static CHAR16 *paths[] = {
        L"\\EFI\\ubuntu\\shimx64.efi",
        L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"
    };
    EFI_HANDLE *handles=NULL;
    UINTN handle_count=0;
    /* EFI file paths are relative to each filesystem handle discovered here. */
    EFI_STATUS last_status=uefi_call_wrapper(BS->LocateHandleBuffer,5,ByProtocol,
                                              &gEfiSimpleFileSystemProtocolGuid,
                                              NULL,&handle_count,&handles);
    if(EFI_ERROR(last_status)) return last_status;

    last_status=EFI_NOT_FOUND;
    for(UINTN i=0; i<handle_count; i++) {
        EFI_DEVICE_PATH *device_path=FileDevicePath(handles[i],paths[selected]);
        if(!device_path) {
            last_status=EFI_OUT_OF_RESOURCES;
            continue;
        }
        EFI_HANDLE child=NULL;
        /* LoadImage with BootPolicy FALSE enforces firmware image verification. */
        EFI_STATUS status=uefi_call_wrapper(BS->LoadImage,6,FALSE,image,device_path,
                                             NULL,0,&child);
        uefi_call_wrapper(BS->FreePool,1,device_path);
        if(EFI_ERROR(status)) {
            if(status!=EFI_NOT_FOUND) last_status=status;
            continue;
        }

        UINTN exit_data_size=0;
        CHAR16 *exit_data=NULL;
        status=uefi_call_wrapper(BS->StartImage,3,child,&exit_data_size,&exit_data);
        if(exit_data) uefi_call_wrapper(BS->FreePool,1,exit_data);
        EFI_STATUS unload_status=uefi_call_wrapper(BS->UnloadImage,1,child);
        if(EFI_ERROR(status)) last_status=status;
        else if(EFI_ERROR(unload_status)) last_status=unload_status;
        else last_status=EFI_ABORTED;
        break;
    }
    if(handles) uefi_call_wrapper(BS->FreePool,1,handles);
    return last_status;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *st) {
    InitializeLib(image,st);
    /* Require a usable GOP framebuffer before allocating or drawing the UI. */
    EFI_STATUS status=uefi_call_wrapper(BS->LocateProtocol,3,&gEfiGraphicsOutputProtocolGuid,
                                        NULL,(VOID**)&gop);
    if(EFI_ERROR(status)) { Print(L"Graphics Output Protocol unavailable.\n"); return status; }
    sw=gop->Mode->Info->HorizontalResolution;
    sh=gop->Mode->Info->VerticalResolution;
    if(sw<320 || sh<240) return EFI_UNSUPPORTED;
    if(sw>((UINTN)-1)/sizeof(*pixels)/sh) return EFI_BAD_BUFFER_SIZE;
    status=uefi_call_wrapper(BS->AllocatePool,3,EfiLoaderData,sw*sh*sizeof(*pixels),
                             (VOID**)&pixels);
    if(EFI_ERROR(status)) return status;
    uefi_call_wrapper(ST->ConOut->EnableCursor,2,ST->ConOut,FALSE);
    EFI_EVENT timer;
    status=uefi_call_wrapper(BS->CreateEvent,5,EVT_TIMER,TPL_CALLBACK,NULL,NULL,&timer);
    if(EFI_ERROR(status)) {
        uefi_call_wrapper(BS->FreePool,1,pixels);
        return status;
    }
    status=uefi_call_wrapper(BS->SetTimer,3,timer,TimerPeriodic,10000000);
    if(EFI_ERROR(status)) {
        uefi_call_wrapper(BS->CloseEvent,1,timer);
        uefi_call_wrapper(BS->FreePool,1,pixels);
        return status;
    }
    UINTN selected=0, seconds=10;
    BOOLEAN paused=FALSE, complete=FALSE, boot_error=FALSE;
    EFI_STATUS boot_status=EFI_SUCCESS;
    /* WaitForEvent uses index 0 for keys and index 1 for the periodic timer. */
    EFI_EVENT events[2]={ST->ConIn->WaitForKey,timer};
    status=draw(selected,seconds,paused,complete,EFI_SUCCESS);
    if(EFI_ERROR(status)) {
        EFI_GRAPHICS_OUTPUT_BLT_PIXEL error_color=col(180,20,20);
        uefi_call_wrapper(gop->Blt,10,gop,&error_color,EfiBltVideoFill,0,0,0,0,sw,sh,0);
        uefi_call_wrapper(BS->CloseEvent,1,timer);
        uefi_call_wrapper(BS->FreePool,1,pixels);
        return status;
    }
    while(TRUE) {
        UINTN idx=0;
        /* Wait for either a keypress or one countdown tick. */
        status=uefi_call_wrapper(BS->WaitForEvent,3,2,events,&idx);
        if(EFI_ERROR(status)) break;
        if(idx==1) {
            if(!paused && seconds>0) {
                seconds--;
                if(seconds==0) {
                    complete=TRUE;
                    status=draw(selected,seconds,paused,complete,EFI_SUCCESS);
                    if(EFI_ERROR(status)) break;
                    /* If the child returns, keep the selector available for recovery. */
                    boot_status=start_selected_image(image,selected);
                    boot_error=TRUE;
                    paused=TRUE;
                    complete=FALSE;
                }
                status=draw(selected,seconds,paused,complete,
                            boot_error ? boot_status : EFI_SUCCESS);
                if(EFI_ERROR(status)) break;
            }
        } else {
            EFI_INPUT_KEY key;
            if(EFI_ERROR(uefi_call_wrapper(ST->ConIn->ReadKeyStroke,2,ST->ConIn,&key))) continue;
            if(key.ScanCode==SCAN_LEFT || key.ScanCode==SCAN_RIGHT) {
                selected=1-selected;
                paused=TRUE;
                boot_error=FALSE;
            } else if(key.UnicodeChar==CHAR_CARRIAGE_RETURN) {
                complete=TRUE;
                status=draw(selected,seconds,paused,complete,EFI_SUCCESS);
                if(EFI_ERROR(status)) break;
                boot_status=start_selected_image(image,selected);
                boot_error=TRUE;
                paused=TRUE;
                complete=FALSE;
            }
            else if(key.ScanCode==SCAN_ESC) {
                paused=TRUE;
                complete=FALSE;
                seconds=10;
                boot_error=FALSE;
            }
            status=draw(selected,seconds,paused,complete,
                        boot_error ? boot_status : EFI_SUCCESS);
            if(EFI_ERROR(status)) break;
        }
    }
    uefi_call_wrapper(BS->CloseEvent,1,timer);
    uefi_call_wrapper(BS->FreePool,1,pixels);
    uefi_call_wrapper(ST->ConOut->ClearScreen,1,ST->ConOut);
    if(EFI_ERROR(status)) Print(L"MinimalBoot stopped with error %r.\n",status);
    return status;
}
