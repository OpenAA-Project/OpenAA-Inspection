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

#include "PropertyWorld3DForm.h"
#include "ui_PropertyWorld3DForm.h"
#include "XPropertyWorld3DPacket.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QTableWidgetItem>
#include <QPixmap>
#include <QLabel>
#include <QApplication>
#include <QMessageBox>
#include <cmath>

extern	const	char	*sRoot;
extern	const	char	*sName;

PropertyWorld3DForm::PropertyWorld3DForm(LayersBase *Base ,QWidget *parent) :
    GUIFormBase(Base,parent),
    ui(new Ui::PropertyWorld3DForm),
    m_holdTimer(new QTimer(this)),
    m_holdAxis(HoldNone),
    m_holdSign(0.0),
    m_updatingUi(false),
    m_inTimerTick(false)
{
    ui->setupUi(this);

    m_holdTimer->setInterval(40); // 25fps smooth continuous camera movement
    connect(m_holdTimer, &QTimer::timeout, this, &PropertyWorld3DForm::onHoldTimerTimeout);

    // Connect press-and-hold camera control buttons
    SetupHoldButton(ui->pushButtonPosXMinus,  HoldPosX,  -1.0);
    SetupHoldButton(ui->pushButtonPosXPlus,   HoldPosX,  +1.0);
    SetupHoldButton(ui->pushButtonPosYMinus,  HoldPosY,  -1.0);
    SetupHoldButton(ui->pushButtonPosYPlus,   HoldPosY,  +1.0);
    SetupHoldButton(ui->pushButtonPosZMinus,  HoldPosZ,  -1.0);
    SetupHoldButton(ui->pushButtonPosZPlus,   HoldPosZ,  +1.0);
    SetupHoldButton(ui->pushButtonRollMinus,  HoldRoll,  -1.0);
    SetupHoldButton(ui->pushButtonRollPlus,   HoldRoll,  +1.0);
    SetupHoldButton(ui->pushButtonYawMinus,   HoldYaw,   -1.0);
    SetupHoldButton(ui->pushButtonYawPlus,    HoldYaw,   +1.0);
    SetupHoldButton(ui->pushButtonPitchMinus, HoldPitch, -1.0);
    SetupHoldButton(ui->pushButtonPitchPlus,  HoldPitch, +1.0);

    // Real-time update on direct spinbox edits
    connect(ui->doubleSpinBoxViewPosX,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);
    connect(ui->doubleSpinBoxViewPosY,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);
    connect(ui->doubleSpinBoxViewPosZ,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);
    connect(ui->doubleSpinBoxViewRoll,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);
    connect(ui->doubleSpinBoxViewYaw,   QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);
    connect(ui->doubleSpinBoxViewPitch, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onCameraPosOrAngleChanged);

    connect(ui->doubleSpinBoxViewDirX,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onViewDirSpinBoxChanged);
    connect(ui->doubleSpinBoxViewDirY,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onViewDirSpinBoxChanged);
    connect(ui->doubleSpinBoxViewDirZ,  QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &PropertyWorld3DForm::onViewDirSpinBoxChanged);

    UpdateViewInfoLabel();
    QTimer::singleShot(100, this, [this](){
        UpdateOrthoViews();
    });
}

PropertyWorld3DForm::~PropertyWorld3DForm()
{
    m_holdTimer->stop();
    delete ui;
}

World3DBase	*PropertyWorld3DForm::GetWorld3DBase(void)
{
	return (World3DBase *)GetLayersBase()->GetAlgorithmBase(/**/"Basic",/**/"World3D");
}

void PropertyWorld3DForm::SetupHoldButton(QPushButton *btn, HoldAxis axis, double sign)
{
    connect(btn, &QPushButton::pressed, this, [this, axis, sign](){
        StartHold(axis, sign);
    });
    connect(btn, &QPushButton::released, this, [this](){
        StopHold();
    });
}

void PropertyWorld3DForm::StartHold(HoldAxis axis, double sign)
{
    m_holdAxis = axis;
    m_holdSign = sign;
    ApplyOneStep();
    m_holdTimer->start();
}

void PropertyWorld3DForm::StopHold(void)
{
    m_holdTimer->stop();
    if(m_holdAxis != HoldNone){
        m_holdAxis = HoldNone;
        m_holdSign = 0.0;
        UpdateRayIntersectResult();
        UpdateOrthoViews();
    }
}

void PropertyWorld3DForm::onHoldTimerTimeout()
{
    if(m_inTimerTick || m_holdAxis == HoldNone){
        return;
    }
    m_inTimerTick = true;
    ApplyOneStep();
    m_inTimerTick = false;
}

void PropertyWorld3DForm::ApplyOneStep(void)
{
    const double moveStep  = ui->doubleSpinBoxMoveStep->value();
    const double angleStep = ui->doubleSpinBoxAngleStep->value();

    m_updatingUi = true;
    switch(m_holdAxis){
        case HoldPosX:
            ui->doubleSpinBoxViewPosX->setValue(ui->doubleSpinBoxViewPosX->value() + m_holdSign * moveStep);
            break;
        case HoldPosY:
            ui->doubleSpinBoxViewPosY->setValue(ui->doubleSpinBoxViewPosY->value() + m_holdSign * moveStep);
            break;
        case HoldPosZ:
            ui->doubleSpinBoxViewPosZ->setValue(ui->doubleSpinBoxViewPosZ->value() + m_holdSign * moveStep);
            break;
        case HoldRoll: {
            double v = ui->doubleSpinBoxViewRoll->value() + m_holdSign * angleStep;
            if(v > 180.0) v -= 360.0;
            if(v < -180.0) v += 360.0;
            ui->doubleSpinBoxViewRoll->setValue(v);
            break;
        }
        case HoldYaw: {
            double v = ui->doubleSpinBoxViewYaw->value() + m_holdSign * angleStep;
            if(v > 180.0) v -= 360.0;
            if(v < -180.0) v += 360.0;
            ui->doubleSpinBoxViewYaw->setValue(v);
            break;
        }
        case HoldPitch: {
            double v = qBound(-89.5, ui->doubleSpinBoxViewPitch->value() + m_holdSign * angleStep, 89.5);
            ui->doubleSpinBoxViewPitch->setValue(v);
            break;
        }
        default:
            break;
    }
    SyncDirFromAngles();
    m_updatingUi = false;

    SendViewAndRepaint(false);
}

void PropertyWorld3DForm::SyncDirFromAngles(void)
{
    QVector3D r, u, f;
    ComputeWorld3DCameraBasis(
        ui->doubleSpinBoxViewYaw->value(),
        ui->doubleSpinBoxViewPitch->value(),
        ui->doubleSpinBoxViewRoll->value(),
        r, u, f);

    ui->doubleSpinBoxViewDirX->setValue(f.x());
    ui->doubleSpinBoxViewDirY->setValue(f.y());
    ui->doubleSpinBoxViewDirZ->setValue(f.z());
}

void PropertyWorld3DForm::SyncAnglesFromDir(void)
{
    double yawDeg = 0.0, pitchDeg = 0.0;
    ComputeWorld3DYawPitchFromDir(
        ui->doubleSpinBoxViewDirX->value(),
        ui->doubleSpinBoxViewDirY->value(),
        ui->doubleSpinBoxViewDirZ->value(),
        yawDeg, pitchDeg);

    ui->doubleSpinBoxViewYaw->setValue(yawDeg);
    ui->doubleSpinBoxViewPitch->setValue(pitchDeg);
}

void PropertyWorld3DForm::onCameraPosOrAngleChanged(double)
{
    if(m_updatingUi){
        return;
    }
    m_updatingUi = true;
    SyncDirFromAngles();
    m_updatingUi = false;

    SendViewAndRepaint(true);
}

void PropertyWorld3DForm::onViewDirSpinBoxChanged(double)
{
    if(m_updatingUi){
        return;
    }
    m_updatingUi = true;
    SyncAnglesFromDir();
    m_updatingUi = false;

    SendViewAndRepaint(true);
}

void PropertyWorld3DForm::UpdateViewInfoLabel(void)
{
    const QChar rho(0x03C1);
    const QChar deg(0x00B0);

    ui->labelViewInfo->setText(
        QString("Eye: (%1, %2, %3)  [%7:%8%11  Y:%9%11  P:%10%11]\n"
                "Dir: (%4, %5, %6)")
            .arg(ui->doubleSpinBoxViewPosX->value(), 0, 'f', 1)
            .arg(ui->doubleSpinBoxViewPosY->value(), 0, 'f', 1)
            .arg(ui->doubleSpinBoxViewPosZ->value(), 0, 'f', 1)
            .arg(ui->doubleSpinBoxViewDirX->value(), 0, 'f', 3)
            .arg(ui->doubleSpinBoxViewDirY->value(), 0, 'f', 3)
            .arg(ui->doubleSpinBoxViewDirZ->value(), 0, 'f', 3)
            .arg(rho)
            .arg(ui->doubleSpinBoxViewRoll->value(),  0, 'f', 1)
            .arg(ui->doubleSpinBoxViewYaw->value(),   0, 'f', 1)
            .arg(ui->doubleSpinBoxViewPitch->value(), 0, 'f', 1)
            .arg(deg));
}

void PropertyWorld3DForm::SendViewAndRepaint(bool updateHitResult)
{
    const double px    = ui->doubleSpinBoxViewPosX->value();
    const double py    = ui->doubleSpinBoxViewPosY->value();
    const double pz    = ui->doubleSpinBoxViewPosZ->value();
    const double dx    = ui->doubleSpinBoxViewDirX->value();
    const double dy    = ui->doubleSpinBoxViewDirY->value();
    const double dz    = ui->doubleSpinBoxViewDirZ->value();
    const double roll  = ui->doubleSpinBoxViewRoll->value();
    const double yaw   = ui->doubleSpinBoxViewYaw->value();
    const double pitch = ui->doubleSpinBoxViewPitch->value();

    for(int page = 0; page < GetPageNumb(); page++){
        int GlobalPage = GetLayersBase()->GetGlobalPageFromLocal(page);
        GUICmdSetWorld3DViewPoint RCmd(GetLayersBase(), sRoot, sName, GlobalPage);
        RCmd.ViewPosX  = px;
        RCmd.ViewPosY  = py;
        RCmd.ViewPosZ  = pz;
        RCmd.ViewDirX  = dx;
        RCmd.ViewDirY  = dy;
        RCmd.ViewDirZ  = dz;
        RCmd.ViewRoll  = roll;
        RCmd.ViewYaw   = yaw;
        RCmd.ViewPitch = pitch;
        RCmd.Send(NULL, GlobalPage, 0);
    }

    UpdateViewInfoLabel();
    if(updateHitResult){
        UpdateRayIntersectResult();
    }
    UpdateOrthoViews();
    BroadcastRepaintAll();
}

void PropertyWorld3DForm::on_pushButtonAddStepFile_clicked()
{
    QStringList FileNames = QFileDialog::getOpenFileNames(
                                this,
                                /**/"Load step files",
                                QString(),
                                /**/"Step file(*.step *.stp);;All files(*.*)");
    if(FileNames.isEmpty() == true){
        return;
    }

    const bool wasEmpty = (ui->tableWidgetStepFile->rowCount() == 0);
    bool   loadedAny = false;
    bool   hasFitBox = false;
    double fitMinX = 0.0, fitMinY = 0.0, fitMinZ = 0.0;
    double fitMaxX = 0.0, fitMaxY = 0.0, fitMaxZ = 0.0;

    QApplication::setOverrideCursor(Qt::WaitCursor);
    for(const QString &FilePath : FileNames){
        if(QFile::exists(FilePath) == false){
            QApplication::restoreOverrideCursor();
            QMessageBox::warning(this, /**/"Load STEP Error", QString("File does not exist:\n%1").arg(FilePath));
            QApplication::setOverrideCursor(Qt::WaitCursor);
            continue;
        }

        const QString BaseName = QFileInfo(FilePath).fileName();
        bool    allPagesOk = true;
        QString lastError;

        for(int page = 0; page < GetPageNumb(); page++){
            int GlobalPage = GetLayersBase()->GetGlobalPageFromLocal(page);
            GUICmdLoadStepFile    RCmd(GetLayersBase(), sRoot, sName, GlobalPage);
            GUICmdAckLoadStepFile ACmd(GetLayersBase(), sRoot, sName, GlobalPage);
            RCmd.FilePath = FilePath;
            RCmd.FileName = BaseName;

            if(RCmd.Send(GlobalPage, 0, ACmd) == false || ACmd.Success == false){
                allPagesOk = false;
                lastError  = ACmd.ErrorMessage.isEmpty()
                    ? QStringLiteral("Packet transmission or STEP parsing failed.")
                    : ACmd.ErrorMessage;
            }
            else if(ACmd.HasBBox){
                if(!hasFitBox){
                    fitMinX = ACmd.BBoxMinX; fitMinY = ACmd.BBoxMinY; fitMinZ = ACmd.BBoxMinZ;
                    fitMaxX = ACmd.BBoxMaxX; fitMaxY = ACmd.BBoxMaxY; fitMaxZ = ACmd.BBoxMaxZ;
                    hasFitBox = true;
                }
                else{
                    fitMinX = qMin(fitMinX, ACmd.BBoxMinX); fitMinY = qMin(fitMinY, ACmd.BBoxMinY); fitMinZ = qMin(fitMinZ, ACmd.BBoxMinZ);
                    fitMaxX = qMax(fitMaxX, ACmd.BBoxMaxX); fitMaxY = qMax(fitMaxY, ACmd.BBoxMaxY); fitMaxZ = qMax(fitMaxZ, ACmd.BBoxMaxZ);
                }
            }
        }

        if(allPagesOk){
            int row = ui->tableWidgetStepFile->rowCount();
            ui->tableWidgetStepFile->insertRow(row);
            ui->tableWidgetStepFile->setItem(row, 0, new QTableWidgetItem(BaseName));
            loadedAny = true;
        }
        else{
            QApplication::restoreOverrideCursor();
            QMessageBox::warning(this, /**/"Load STEP Error",
                QString("Failed to load %1:\n%2").arg(BaseName, lastError));
            QApplication::setOverrideCursor(Qt::WaitCursor);
        }
    }
    QApplication::restoreOverrideCursor();

    if(loadedAny){
        // Auto-frame the camera on the first loaded model so large/offset models are immediately visible
        if(wasEmpty && hasFitBox){
            const double cx = 0.5 * (fitMinX + fitMaxX);
            const double cy = 0.5 * (fitMinY + fitMaxY);
            const double cz = 0.5 * (fitMinZ + fitMaxZ);
            const double dx = fitMaxX - fitMinX;
            const double dy = fitMaxY - fitMinY;
            const double dz = fitMaxZ - fitMinZ;
            const double diag = std::sqrt(dx * dx + dy * dy + dz * dz);
            const double eyeDist = qMax(100.0, diag * 1.5);

            m_updatingUi = true;
            ui->doubleSpinBoxViewPosX->setValue(cx);
            ui->doubleSpinBoxViewPosY->setValue(cy);
            ui->doubleSpinBoxViewPosZ->setValue(fitMaxZ + eyeDist);
            ui->doubleSpinBoxViewRoll->setValue(0.0);
            ui->doubleSpinBoxViewYaw->setValue(0.0);
            ui->doubleSpinBoxViewPitch->setValue(0.0);
            SyncDirFromAngles();
            m_updatingUi = false;

            SendViewAndRepaint(true);
        }
        else{
            UpdateRayIntersectResult();
            UpdateOrthoViews();
            BroadcastRepaintAll();
        }
    }
}

void PropertyWorld3DForm::on_pushButtonApplyView_clicked()
{
    SendViewAndRepaint(true);
}

void PropertyWorld3DForm::UpdateOrthoViews(void)
{
    if(GetPageNumb() <= 0){
        return;
    }
    QLabel *viewLabels[6] = {
        ui->labelViewTop,
        ui->labelViewBottom,
        ui->labelViewFront,
        ui->labelViewBack,
        ui->labelViewLeft,
        ui->labelViewRight
    };

    // Fixed thumbnail resolution matching fixed 115x95 label frames (excluding 1px border)
    static constexpr int kOrthoImgW = 113;
    static constexpr int kOrthoImgH = 93;

    int GlobalPage = GetLayersBase()->GetGlobalPageFromLocal(0);
    GUICmdReqWorld3DOrthoViews RCmd(GetLayersBase(), sRoot, sName, GlobalPage);
    GUICmdAckWorld3DOrthoViews ACmd(GetLayersBase(), sRoot, sName, GlobalPage);
    RCmd.ImageWidth  = kOrthoImgW;
    RCmd.ImageHeight = kOrthoImgH;

    if(RCmd.Send(GlobalPage, 0, ACmd) == true){
        for(int i = 0; i < 6; i++){
            if(!ACmd.Images[i].isNull()){
                viewLabels[i]->setPixmap(QPixmap::fromImage(ACmd.Images[i]));
            }
        }
    }
}

void PropertyWorld3DForm::UpdateRayIntersectResult(void)
{
    const double px = ui->doubleSpinBoxViewPosX->value();
    const double py = ui->doubleSpinBoxViewPosY->value();
    const double pz = ui->doubleSpinBoxViewPosZ->value();
    const double dx = ui->doubleSpinBoxViewDirX->value();
    const double dy = ui->doubleSpinBoxViewDirY->value();
    const double dz = ui->doubleSpinBoxViewDirZ->value();

    bool   bestHit = false;
    double bestDist = 0.0;
    double hitX = 0.0, hitY = 0.0, hitZ = 0.0;
    double normX = 0.0, normY = 0.0, normZ = 1.0;
    QString hitFile;

    for(int page = 0; page < GetPageNumb(); page++){
        int GlobalPage = GetLayersBase()->GetGlobalPageFromLocal(page);
        GUICmdReqWorld3DRayIntersect RCmd(GetLayersBase(), sRoot, sName, GlobalPage);
        GUICmdAckWorld3DRayIntersect ACmd(GetLayersBase(), sRoot, sName, GlobalPage);
        RCmd.ViewPosX = px;
        RCmd.ViewPosY = py;
        RCmd.ViewPosZ = pz;
        RCmd.ViewDirX = dx;
        RCmd.ViewDirY = dy;
        RCmd.ViewDirZ = dz;

        if(RCmd.Send(GlobalPage, 0, ACmd) == true && ACmd.Hit == true){
            if(!bestHit || ACmd.Distance < bestDist){
                bestHit  = true;
                bestDist = ACmd.Distance;
                hitX     = ACmd.HitX;
                hitY     = ACmd.HitY;
                hitZ     = ACmd.HitZ;
                normX    = ACmd.NormalX;
                normY    = ACmd.NormalY;
                normZ    = ACmd.NormalZ;
                hitFile  = ACmd.HitFileName;
            }
        }
    }

    if(bestHit == true){
        // Tangent plane equation: Nx*x + Ny*y + Nz*z + D = 0
        const double planeD = -(normX * hitX + normY * hitY + normZ * hitZ);
        ui->labelHitResult->setText(
            QString("Hit: %1 (Dist: %2)\n"
                    "Point : (%3, %4, %5)\n"
                    "Normal: (%6, %7, %8)\n"
                    "Plane : %6*x + %7*y + %8*z + (%9) = 0")
                .arg(hitFile)
                .arg(bestDist, 0, 'f', 3)
                .arg(hitX, 0, 'f', 3).arg(hitY, 0, 'f', 3).arg(hitZ, 0, 'f', 3)
                .arg(normX, 0, 'f', 4).arg(normY, 0, 'f', 4).arg(normZ, 0, 'f', 4)
                .arg(planeD, 0, 'f', 3));
    }
    else{
        ui->labelHitResult->setText(/**/"No intersection");
    }
}