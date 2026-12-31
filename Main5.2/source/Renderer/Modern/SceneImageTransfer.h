#pragma once
// Capture after legacy drawing has finished. Intermediate legacy passes are free
// to bind framebuffer 0; they no longer redirect the scene away from our input.
namespace SceneImageTransfer {
struct Result { bool color,depth; GLenum colorError,depthError; };
inline Result Copy(GLuint source,GLuint destination,const GLint* viewport,int width,int height,bool copyDepth){
    Result result={false,false,GL_NO_ERROR,GL_NO_ERROR};
    GLint read=0,draw=0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
    const GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
    if(source==0){GLboolean doubled=GL_FALSE;glGetBooleanv(GL_DOUBLEBUFFER,&doubled);glReadBuffer(doubled?GL_BACK:GL_FRONT);}
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,destination);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    // A previous renderer error is not attributed to this transfer.
    for(int i=0;i<16 && glGetError()!=GL_NO_ERROR;++i){}
    glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+viewport[2],viewport[1]+viewport[3],0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
    result.colorError=glGetError();result.color=result.colorError==GL_NO_ERROR;
    if(result.color && copyDepth){
        glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+viewport[2],viewport[1]+viewport[3],0,0,width,height,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        result.depthError=glGetError();result.depth=result.depthError==GL_NO_ERROR;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,read);
    if(scissor)glEnable(GL_SCISSOR_TEST);
    return result;
}
}
