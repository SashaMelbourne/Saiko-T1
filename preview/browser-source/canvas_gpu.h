// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "canvas.h"
#include <QtQuick/QQuickItem>
#include <QtQuick/QSGGeometryNode>
#include <QtQuick/QSGRendererInterface>
#include <QtQuick/QSGMaterial>

namespace FocusCanvas {
// At a half-pixel origin Qt can clip the last texture row to the
// snapped widget boundary. Keep both coverage layers on the visible grid.
inline int extent(qreal start,qreal length,qreal scale) {
    return qMin(qRound(length*scale),qRound((start+length)*scale)-qRound(start*scale));
}

// Qt paints its widget backing store *over* the scene. The scene must
// already contain fractional coverage at the same physical edge. Simply
// wiping whole fragments is particularly visible with dark chrome.
class EraseShader final : public QSGMaterialShader {
  public:
    EraseShader() {
        setFlag(UpdatesGraphicsPipelineState);
        setShaderFileName(VertexStage,":/assets/canvas.vert.qsb");
        setShaderFileName(FragmentStage,":/assets/canvas.frag.qsb");
    }
    bool updateUniformData(RenderState &s,QSGMaterial *,QSGMaterial *last) override {
        if (last && !s.isMatrixDirty()) return false;
        const auto matrix=s.combinedMatrix();
        memcpy(s.uniformData()->data(),matrix.constData(),64);
        return true;
    }
    bool updateGraphicsPipelineState(RenderState &,GraphicsPipelineState *p,
                                     QSGMaterial *,QSGMaterial *) override {
        p->blendEnable=true;
        p->srcColor=p->srcAlpha=GraphicsPipelineState::Zero;
        p->dstColor=GraphicsPipelineState::OneMinusSrcColor;
        p->dstAlpha=GraphicsPipelineState::OneMinusSrcAlpha;
        p->separateBlendFactors=true;
        return true;
    }
};
class EraseMaterial final : public QSGMaterial {
  public:
    EraseMaterial() { setFlag(Blending); setFlag(NoBatching); }
    QSGMaterialType *type() const override {
        static QSGMaterialType type;
        return &type;
    }
    QSGMaterialShader *createShader(QSGRendererInterface::RenderMode) const override {
        return new EraseShader;
    }
};

class Cutout final : public QQuickItem {
    int radius = 0, surfaceAlpha = 0;
    qreal dpr=0;
    QPoint offset;
    QRect editor;
    int curve=0;
    using Point=QSGGeometry::TexturedPoint2D;
    QSGNode *updatePaintNode(QSGNode *node,UpdatePaintNodeData *) override {
        delete node;
        if (!radius || !window() || width()<2*radius || height()<2*radius ||
            window()->rendererInterface()->graphicsApi()==QSGRendererInterface::Software)
            return nullptr;
        const auto d=window()->effectiveDevicePixelRatio();
        // One tiny mask of the common DS path at this scale. No web pixels,
        // render-to-texture pass, per-frame CPU work, or viewport-sized image.
        const int n=qCeil(radius*d)+1;
        QImage tile(n,n,QImage::Format_ARGB32_Premultiplied);
        tile.fill(Qt::transparent);
        {
            QPainter p(&tile);
            p.setRenderHint(QPainter::Antialiasing);
            p.scale(d,d);
            p.fillPath(outline(QRectF(0,0,n*2/d,n*2/d),radius),Qt::white);
        }
        QList<Point> vertices;
        const qreal w=extent(offset.x(),width(),d), h=extent(offset.y(),height(),d);
        for (int y=0;y<n;++y) for (int x=0;x<n;) {
            const int c=qAlpha(tile.pixel(x,y));
            if (c==255) break;
            int end=x+1;
            while (end<n && qAlpha(tile.pixel(end,y))==c) ++end;
            // The overlay contributes alpha A*(1-C). Leave a destination
            // weight C/(1-A*(1-C)) to recover exactly C after source-over.
            const float coverage=c/255.f;
            const float erase=c ? 1.f-coverage/(1.f-surfaceAlpha/255.f*(1.f-coverage)) : 1.f;
            for (bool right:{false,true}) for (bool bottom:{false,true}) {
                const auto add=[&](int a,int b) {
                    Point v;
                    v.set((right?w-a:a)/d,(bottom?h-b:b)/d,erase,1.f-coverage);
                    vertices<<v;
                };
                add(x,y); add(end,y); add(x,y+1);
                add(x,y+1); add(end,y); add(end,y+1);
            }
            x=end;
        }
        if (!editor.isEmpty() && curve>0) {
            // Same GPU scissors as the page corners. Only the two lower
            // curves meet the document. No access to its pixels or a readback.
            const int l=qRound(editor.x()*d)-qRound(offset.x()*d);
            // A fractional-origin widget shares the parent's clip boundary.
            // Rounding its extent independently leaks a wallpaper pixel.
            const int r=qRound((editor.x()+editor.width())*d)-qRound(offset.x()*d);
            const int b=qRound((editor.y()+editor.height())*d)-qRound(offset.y()*d);
            const int m=qCeil(curve*d)+1;
            auto cut=[&](int x,int y,int end,int bottom,float k=1.f) {
                if (y>=bottom || x>=end || k<=0) return;
                auto add=[&](int xx,int yy) {
                    Point point;
                    const float fade=k==1.f?1.f:1.f-(1.f-k)/(1.f-k*surfaceAlpha/255.f);
                    point.set(xx/d,yy/d,fade,k);
                    vertices<<point;
                };
                add(x,y); add(end,y); add(x,bottom);
                add(x,bottom); add(end,y); add(end,bottom);
            };
            if (b>m && r-l>2*m) {
                cut(l,0,r,b-m);
                cut(l+m,b-m,r-m,b);
                QImage corner(m,m,QImage::Format_ARGB32_Premultiplied);
                corner.fill(Qt::transparent);
                QPainter painter(&corner);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.scale(d,d);
                painter.fillPath(outline(QRectF(0,0,m*2/d,m*2/d),curve),Qt::white);
                painter.end();
                for (int y=0;y<m;++y) for (int x=0;x<m;) {
                    const int value=qAlpha(corner.pixel(x,y));
                    int end=x+1;
                    while (end<m && value==qAlpha(corner.pixel(end,y))) ++end;
                    cut(l+x,b-y-1,l+end,b-y,value/255.f);
                    cut(r-end,b-y-1,r-x,b-y,value/255.f);
                    x=end;
                }
            }
        }
        if (vertices.empty()) return nullptr;
        auto *mesh=new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(),vertices.size());
        mesh->setDrawingMode(QSGGeometry::DrawTriangles);
        std::copy(vertices.begin(),vertices.end(),mesh->vertexDataAsTexturedPoint2D());
        auto *nnode=new QSGGeometryNode;
        nnode->setGeometry(mesh);
        nnode->setFlag(QSGNode::OwnsGeometry);
        nnode->setMaterial(new EraseMaterial);
        nnode->setFlag(QSGNode::OwnsMaterial);
        return nnode;
    }
  public:
    explicit Cutout(QQuickItem *scene):QQuickItem(scene) {
        setParent(scene);
        setFlag(ItemHasContents);
        const auto resize = [this,scene] { setSize(scene->size()); update(); };
        connect(scene,&QQuickItem::widthChanged,this,resize);
        connect(scene,&QQuickItem::heightChanged,this,resize);
        setAcceptedMouseButtons(Qt::NoButton);
        setAcceptTouchEvents(false);
        setFocusPolicy(Qt::NoFocus);
        setZ(100);
    }
    void align(int r, int alpha, QPoint position, QRect block, int rounding) {
        const auto d=window()?window()->effectiveDevicePixelRatio():1.;
        if (offset==position && r==radius && surfaceAlpha==alpha && dpr==d && size()==parentItem()->size()
            && editor==block && curve==rounding) return;
        editor=block;
        curve=rounding;
        offset=position; radius=r; surfaceAlpha=alpha; dpr=d;
        setSize(parentItem()->size());
        update();
    }
};
class Clip {
    QPointer<Cutout> edge;
  public:
    bool sync(QWebEngineView *view,int r,int alpha,QRect block={},int curve=0) {
        auto *quick=view->findChild<QQuickWidget *>();
        if (!quick || !quick->quickWindow()) return false;
        auto *scene=quick->quickWindow()->contentItem();
        if (!scene) return false;
        if (!edge || edge->parentItem()!=scene) {
            if (edge) edge->deleteLater();
            edge=new Cutout(scene);
        }
        edge->align(r,alpha,view->pos(),block,curve);
        const auto api=quick->quickWindow()->rendererInterface()->graphicsApi();
        return api!=QSGRendererInterface::Software && api!=QSGRendererInterface::Unknown && r>0;
    }
};
}
