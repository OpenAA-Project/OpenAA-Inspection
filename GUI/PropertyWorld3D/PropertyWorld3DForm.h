/*
 * Copyright (C) 2025
 * Author : Masatoshi Sasai ,MEGATRADE corporation
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef PROPERTYWORLD3DFORM_H
#define PROPERTYWORLD3DFORM_H

#include "XGUIFormBase.h"
#include "XWorld3D.h"
#include <QTimer>

namespace Ui {
class PropertyWorld3DForm;
}

class PropertyWorld3DForm : public GUIFormBase
{
    Q_OBJECT

public:
    explicit PropertyWorld3DForm(LayersBase *Base ,QWidget *parent = nullptr);
    ~PropertyWorld3DForm();

private slots:
    void on_pushButtonAddStepFile_clicked();
    void on_pushButtonApplyView_clicked();
    void onHoldTimerTimeout();
    void onCameraPosOrAngleChanged(double);
    void onViewDirSpinBoxChanged(double);

private:
    enum HoldAxis {
        HoldNone = 0,
        HoldPosX,
        HoldPosY,
        HoldPosZ,
        HoldRoll,
        HoldYaw,
        HoldPitch
    };

    Ui::PropertyWorld3DForm *ui;
    QTimer                  *m_holdTimer;
    HoldAxis                 m_holdAxis;
    double                   m_holdSign;
    bool                     m_updatingUi;
    bool                     m_inTimerTick;

    World3DBase *GetWorld3DBase(void);
    void         SetupHoldButton(QPushButton *btn, HoldAxis axis, double sign);
    void         StartHold(HoldAxis axis, double sign);
    void         StopHold(void);
    void         ApplyOneStep(void);
    void         SyncDirFromAngles(void);
    void         SyncAnglesFromDir(void);
    void         SendViewAndRepaint(bool updateHitResult);
    void         UpdateViewInfoLabel(void);
    void         UpdateOrthoViews(void);
    void         UpdateRayIntersectResult(void);
};

#endif // PROPERTYWORLD3DFORM_H