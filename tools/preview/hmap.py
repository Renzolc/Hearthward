import numpy as np, render
moderngl = render.moderngl  # None when the GL package is absent (drawing needs it, collision does not)
def heightmap(model, scale=1.0, yaw=0.0, half=700, res=5.0):
    """Top surface height (z) of a mesh on a grid [-half,half]^2 with cell res; NaN where no geometry."""
    c = render.ctx(); n = int(2 * half / res)
    fbo = c.framebuffer(depth_attachment=c.depth_texture((n, n)))
    fbo.use(); fbo.clear(depth=1.0); c.enable(moderngl.DEPTH_TEST)
    zr = 3000.0
    P = render.ortho(half, half, 0, 2 * zr); V = render.look_at((0, 0, zr), (0, 0, 0), (0, 1, 0))
    M = render.model_matrix((0, 0, 0), yaw, scale)
    prog = render.prog
    prog['mvp'].write((P @ V).T.astype('f4').tobytes()); prog['model'].write(M.T.astype('f4').tobytes())
    prog['mode'].value = 0; prog['hasN'].value = 0
    for part in render.mesh(model):
        if part['mode'] == 3: continue
        part['tex'].use(0); part['vao'].render()
    d = np.frombuffer(fbo.read(attachment=-1, components=1, dtype='f4'), 'f4').reshape(n, n)
    fbo.release()
    z = zr - d * 2 * zr
    z[d >= 1.0] = np.nan
    return z  # row 0 = y=-half
