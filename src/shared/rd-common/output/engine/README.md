# The output stage as a renderer runs it

`engine.h` and `engine.cpp`, compiled by each OpenGL renderer against its own headers (`<rd-vanilla/tr_local.h>` of its tree): the multiplayer's `rd-vanilla`, the single player's `rdsp-vanilla` and `rdjosp-vanilla`. The renderer's boundary keeps the renderer's shape: free functions named `Output_`, the renderer's settings (`cvar_t`), its `glConfig`, its import `ri`.

## In the game

What happens to every image of the three games between the renderer's last drawing and the swap: the scene drawn into the window with the player's brightness. A screenshot, Jedi Outcast's saved picture and a level's shot are read after that pass, so they show what the screen showed.

## Functions

| function | called | what it does |
|---|---|---|
| `Output_Init` | where the renderer starts on a new window (`InitOpenGL`) | loads OpenGL's functions, checks its version, sets `r_ext_multisample_avail` to the most samples the driver allows (the video menus' row offers up to it), makes the stage at `glConfig`'s size with `r_ext_multisample`, sets `glConfig`'s bits of depth and stencil to the scene's and its colour to 32 bits, the textures' and the window's (the texture memory estimates read it); a fatal error with the driver's text when it cannot |
| `Output_Shutdown` | where the renderer stops for a restart of the video (`RE_Shutdown` with `destroyWindow`) | deletes the stage's images and pass |
| `Output_DrawScene` | at the start of each image (`RB_DrawBuffer`), after a read, after the swap | binds the scene for drawing; a changed `r_ext_multisample` is applied first, the scene's images made again |
| `Output_Resize` | when the window's size changed, between two images (the renderer's export `DisplayChanged`, once `glConfig` has the new size) | makes the scene's images again at `glConfig`'s size, the pass kept; a warning when the driver refuses them, the images then as they were |
| `Output_MakeReadable` | before the renderer reads its picture: the dynamic glow's copies, the distortion's capture, the post-render entities' copy, a flare's pixel of depth, the overdraw's stencil, the single player's dissolve | makes the region readable (resolved when multisampled) |
| `Output_Present` | before the swap (`RB_SwapBuffers`), the splash, and before a capture reads the window (`RB_ReadPixels`) | draws the scene into the window's back buffer with `r_gamma` and the dither |
| `Output_BeginImage`, `Output_EndImage` | at an image's first command (`RB_DrawBuffer`) and after its last one (`RB_SwapBuffers`, after `Output_Present`) | while `cl_frameGraph` is on, the graphics card's time between the two, told to the engine some images later (`GraphicsTime`); nothing without OpenGL 3.3's timestamps |
| `RendererPart`, `CardWait` | objects that live as long as a scene is prepared or an image's commands are executed (`RE_RenderScene`, `R_IssueRenderCommands`), and as long as the processor waits for the card (`glFinish`, a flare's `glReadPixels`) | tell the engine what the processor's time goes to (`FramePart`); a wait also stops the graphics card's time |
| `Output_PrintInfo` | in `gfxinfo` | the line `OUTPUT: RGBA16, 4 samples` |

## Rules

- The table of OpenGL's functions is on the heap, the stage pointing to it, both in one object reached through one function (`Running`), from `Output_Init` to `Output_Shutdown`.
- The settings are the renderer's own, registered in each tree's `R_Register`: `r_ext_multisample` (applied at once) and `r_gamma`, read at each pass. `r_ext_multisample_avail` is the stage's answer, for the menus.
- A function called outside `Output_Init` and `Output_Shutdown` does nothing.
