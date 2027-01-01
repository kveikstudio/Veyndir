#pragma once
// The app enters Blood before touching either decoder. The media reader
// stays on the stack and belongs only to the short-lived child process.
extern void lx_thumb_child(VideoReader *);
static void thumbChild(void)
{
    VideoReader session={0};
    lx_thumb_child(&session);
}
