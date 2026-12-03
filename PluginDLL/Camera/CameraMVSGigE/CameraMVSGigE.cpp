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

#include "CameraMVSGigE.h"
#include "XCameraDLL.h"
#include "XDLLType.h"
#include "XDataInLayer.h"
#include "XCriticalFunc.h"
#include "XGeneralFunc.h"
#include "XGUIFormBase.h"
#include "ThreadSequence.h"
#include "XExecuteInspectBase.h"
#include "XEntryPoint.h"
#include "ShowCameraDialog.h"
#include "CameraMVSGigECommon.h"
#include "SelectUserSetDialog.h"

#ifndef _MSC_VER
#include <stdio.h>
#include <string.h>
#define sprintf_s snprintf
#define strcpy_s(dest, size, src) strncpy(dest, src, size); dest[(size)-1] = '\0'
#endif

static  void    FuncCameraOutput(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo, void* pUser);



CamBufferStack::CamBufferStack()
{
    Data=NULL;
    XLen=0;
    YLen=0;
}
CamBufferStack::~CamBufferStack()
{
    if(Data!=NULL){
        delete  []Data;
        Data=NULL;
    }
    XLen=0;
    YLen=0;
}

bool	CamBufferStack::ChangeInfo(int _XLen ,int _YLen)
{
    if(XLen!=_XLen || YLen!=_YLen){
        if(Data!=NULL){
            delete  []Data;
        }
        XLen=_XLen;
        YLen=_YLen;
        Data=new BYTE[XLen*YLen*4+100];
    }
    return true; 
}
CamBufferStack	&CamBufferStack::operator=(const CamBufferStack &src)
{
    ChangeInfo(src.XLen ,src.YLen);
    memcpy(Data,src.Data,XLen*YLen*4+100);
    PixelFormat =src.PixelFormat;
    FrameSize   =src.FrameSize;
    return *this;
}


CameraMVSGigE::CameraMVSGigE(int CamNo ,const QString &_ParamStr,LayersBase *base)
	:CameraHandle(CamNo,base)
{
    IPAddress               = _ParamStr;
	TriggerMode				= MV_TRIGGER_MODE_OFF;
	bSoftWareTriggerCheck	= true;
	TriggerSource			= MV_TRIGGER_SOURCE_SOFTWARE;
    ExposureAuto    =MV_EXPOSURE_AUTO_MODE_OFF;
    ExposureMode    =0;
    ExposureTime    =10000;

    BinningHMode    =1;
    BinningVMode    =1;
    DecimationH     =1;
    DecimationV     =1;

    ReverseX    =false;
    ReverseY    =false;

    AOIMode     =false;
    AOIOffsetX  =0;
    AOIOffsetY  =0;
    AOIWidth    =0;
    AOIHeight   =0;

    BlackLevelEnable    =false;
    BlackLevel          =200;
    WhiteBalance        =0;
 
    BalanceRatioR               =0;
    BalanceRatioG               =0;
    BalanceRatioB               =0;
    BalanceColorTemperatureMode =0;

    CamBuffWPoint   =0;
    CamBuffRPoint   =0;
    CamBuffStockedCount=0;
    for(int i=0;i<MaxCountCamBufferStack;i++){
        CamBuffDim[i]=new CamBufferStack();
    }
    RGBBuff =NULL;
    XLen    =0;
    YLen    =0;
    LocalSocket=NULL;
    ModeLogOut=false;

	connect(&LocalServer,&QLocalServer::newConnection,this,&CameraMVSGigE::SlotNewConnection);
	LocalServer.listen(QString("CameraMVSGigE%1").arg(CamNo));

    //Cam.SetLogMode(true);
}
CameraMVSGigE::~CameraMVSGigE(void)
{
	Cam.Close();
    for(int i=0;i<MaxCountCamBufferStack;i++){
        delete  CamBuffDim[i];
        CamBuffDim[i]=NULL;
    }
}

void    CameraMVSGigE::Release(void)
{
    Cam.Close();
}

bool    CameraMVSGigE::Initial(void)
{
	Version=CMvCamera::GetSDKVersion();

	DevNo=-1;
	
	int nRet = CMvCamera::EnumDevices(MV_GIGE_DEVICE, &m_stDevList);
	if (MV_OK != nRet){
		return false;
	}
    bool    ok;
    int IDNumb=IPAddress.toInt(&ok);
    if(ok==false){
        IDNumb=-1;
    }

	// ch:将值加入到信息列表框中并显示出来 | en:Add value to the information list box and display
	for (unsigned int i = 0; i < m_stDevList.nDeviceNum; i++){
		MV_CC_DEVICE_INFO* pDeviceInfo = m_stDevList.pDeviceInfo[i];
		if (NULL == pDeviceInfo)
		{
		    continue;
		}

		char strUserName[256] = {0};
		if (pDeviceInfo->nTLayerType == MV_GIGE_DEVICE)
		{
		    int nIp1 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0xff000000) >> 24);
		    int nIp2 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x00ff0000) >> 16);
		    int nIp3 = ((m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x0000ff00) >> 8);
		    int nIp4 = (m_stDevList.pDeviceInfo[i]->SpecialInfo.stGigEInfo.nCurrentIp & 0x000000ff);

		    if (strcmp("", (const char *)(pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName)) != 0)
		    {
				memset(strUserName,0,256);
				sprintf_s(strUserName, 256, "%s (%s)", pDeviceInfo->SpecialInfo.stGigEInfo.chUserDefinedName,
					pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber);
		        UserName=strUserName;
		    }
		    else
		    {
		        memset(strUserName,0,256);
		        sprintf_s(strUserName, 256, "%s (%s)", pDeviceInfo->SpecialInfo.stGigEInfo.chModelName,
		            pDeviceInfo->SpecialInfo.stGigEInfo.chSerialNumber);
		        UserName=strUserName;
		    }
			char strBuff[256];
		    sprintf_s(strBuff, 256, "%d.%d.%d.%d", nIp1, nIp2, nIp3, nIp4);
			if(IPAddress.isEmpty()==true){
				IPAddress=strBuff;
				DevNo=i;
				break;
			}
			else if(IPAddress==QString(strBuff)){
				DevNo=i;
				break;
			}
		}
	}
	if(DevNo<0){
		return false;
	}
    GSleep(500);

	int	Ret=Cam.Open(m_stDevList.pDeviceInfo[DevNo]);
    if (MV_OK != Ret){
        return false;
    }
    QThread::msleep(200); // Open直後の安定化ウェイト

    //Cam.SetIntValue("GevHeartbeatTimeout", (unsigned int)3000);

    if (m_stDevList.pDeviceInfo[DevNo]->nTLayerType == MV_GIGE_DEVICE){
        unsigned int nPacketSize = 0;
        nRet = Cam.GetOptimalPacketSize(&nPacketSize);
        if (nRet == MV_OK){
            nRet = Cam.SetIntValue("GevSCPSPacketSize", nPacketSize);
            if(nRet != MV_OK){
                return false;
            }
        }
        else{
            return false;
        }
    }
    int	QlyRet=Cam.SetBayerCvtQuality(1);
    if (MV_OK != QlyRet){
        return false;
    }

    bool TrRet = SetTriggerMode((TriggerMode==MV_TRIGGER_MODE_OFF)?false:true);
    if (TrRet!=true){
        return false;
    }
    int	TrgSrcRet=SetTriggerSource();
    if (MV_OK != TrgSrcRet){
        return false;
    }

    //if (m_stDevList.pDeviceInfo[DevNo]->nTLayerType == MV_GIGE_DEVICE){
    //    unsigned int nPacketSize = 0;
    //    nRet = Cam.GetOptimalPacketSize(&nPacketSize);
    //    if (nRet == MV_OK){
    //        nRet = Cam.SetIntValue("GevSCPSPacketSize",nPacketSize);
    //        if(nRet != MV_OK){
    //            return false;
    //        }
    //    }
    //    else{
    //        return false;
    //    }
    //}
    int RegRet = Cam.RegisterImageCallBack(FuncCameraOutput, this);
    if (MV_OK != RegRet){
        return false;
    }

	Cam.GetDeviceInfo(&stDevInfo);

	return true;
}

bool	CameraMVSGigE::RecoverFromError(void)
{
	bool	IsGrabing = Cam.IsGrabbing();
    if(IsGrabing==true){
        Cam.StopGrabbing();
	}
    Cam.Close();
    GSleep(500);

    int	Ret=Cam.Open(m_stDevList.pDeviceInfo[DevNo]);
    if (MV_OK != Ret){
        return false;
    }
    int	QlyRet=Cam.SetBayerCvtQuality(1);
    if (MV_OK != QlyRet){
        return false;
    }
    int RegRet = Cam.RegisterImageCallBack(FuncCameraOutput, this);
    if (MV_OK != RegRet){
        return false;
    }

    if(IsGrabing==true){
        Cam.StartGrabbing();
	}

	return true;
}

void    CameraMVSGigE::SlotNewConnection()
{
    LocalSocket=LocalServer.nextPendingConnection();
    connect(LocalSocket,&QLocalSocket::readyRead,this,&CameraMVSGigE::SlotReadLocalSocket);
    connect(LocalSocket,&QLocalSocket::disconnected,LocalSocket,&QLocalSocket::deleteLater);
}

void    CameraMVSGigE::SlotReadLocalSocket()
{
    if(LocalSocket!=NULL){
        QByteArray Data=LocalSocket->readAll();
        if(Data.size()>0){
            QString StrData=QString::fromUtf8(Data);
            if(StrData=="R"){
                bool    B=GetLine0();
                if(B==true)
                    LocalSocket->write("T");
                else
                    LocalSocket->write("F");
                LocalSocket->flush();
            }
            else if(StrData=="ST"){
                SetLine1(true);
			}
            else if(StrData=="SF"){
                SetLine1(false);
			}
        }
    }
}

static  void    FuncCameraOutput(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo, void* pUser)
{
    CameraMVSGigE  *Handle=(CameraMVSGigE *)pUser;
    Handle->CaptureImage(pData,pFrameInfo);
}

void	CameraMVSGigE::CaptureImage(unsigned char * pData, MV_FRAME_OUT_INFO_EX* pFrameInfo)
{
    if(CamBuffDim[CamBuffWPoint]->Data!=NULL){
        MutexImageSize.lock();
        memcpy(CamBuffDim[CamBuffWPoint]->Data,pData,pFrameInfo->nFrameLen);
        CamBuffDim[CamBuffWPoint]->FrameSize=pFrameInfo->nFrameLen;
        CamBuffDim[CamBuffWPoint]->PixelFormat=pFrameInfo->enPixelType;

        CamBuffWPoint++;
        if(CamBuffWPoint>=MaxCountCamBufferStack){
            CamBuffWPoint=0;
        }
        CamBuffStockedCount++;
        if(CamBuffStockedCount>=MaxCountCamBufferStack){
            CamBuffStockedCount=MaxCountCamBufferStack;
        }
        MutexImageSize.unlock();
        Cam.SetGrabbing(false);
    }
}

bool	CameraMVSGigE::IsCaptured(void)
{
    MutexImageSize.lock();
    bool    Ret=(CamBuffStockedCount!=0)?true:false;
    MutexImageSize.unlock();
    return Ret;
}

bool	CameraMVSGigE::ChangeInfo(int _XLen ,int _YLen)
{
    MutexImageSize.lock();
    for(int i=0;i<MaxCountCamBufferStack;i++){
        CamBuffDim[i]->ChangeInfo(_XLen ,_YLen);
    }

    if(RGBBuff!=NULL){
        delete  []RGBBuff;
    }
    RGBBuff=new BYTE[_XLen*_YLen*4];
    XLen=_XLen;
    YLen=_YLen;
    MutexImageSize.unlock();

    return true;
}

bool    CameraMVSGigE::ReqSystemChange(CameraReqSystemChangeInfo &caminfo)
{
    int     Width ,Height;

    int CurrentValue ,MaxValue ,MinValue;
    if(GetIntValue	 ("Width",Width ,MaxValue ,MinValue)==false){
        return false;
    }
    if(GetIntValue	 ("Height",Height ,MaxValue ,MinValue)==false){
        return false;
    }
	
    caminfo.LayerNumber=1;
	int	Index = UserName.indexOf('(');
	if(Index>0){
		QString ModelName = UserName.left(Index).trimmed();
		if(ModelName.last(1)=="C"){
            caminfo.LayerNumber=3;
        }
    }

	caminfo.XLen = Width;
	caminfo.YLen = Height;

    return true;
}


bool    CameraMVSGigE::GetLine0(void)
{
    return Cam.GetLine0Input();
}


bool	CameraMVSGigE::SetLine1(bool b)
{
    return Cam.SetLine1Output(b);
}


bool    CameraMVSGigE::SetLineCount(int _YLen)
{
    ChangeInfo(XLen ,_YLen);
    return true;
}
bool    CameraMVSGigE::ShowSetting(void)
{
	ShowCameraDialog	D(this);
	if(D.exec()==true){
        Set(D);
		return true;
	}
	return false;
}

bool    CameraMVSGigE::Set(ShowCameraDialog	&D)
{
    ExposureAuto    =D.ExposureAuto;
    ExposureMode    =D.ExposureMode;
    ExposureTime    =D.ExposureTime;
    Gain            =D.Gain;
    TriggerMode     =D.TriggerMode  ;
    TriggerSource   =D.TriggerSource;
    BinningHMode    =D.BinningHMode ;
    BinningVMode    =D.BinningVMode ;
    DecimationH     =D.DecimationH  ;
    DecimationV     =D.DecimationV  ;
    
    ReverseX        =D.ReverseX    ;
    ReverseY        =D.ReverseY    ;
    
    AOIMode         =D.AOIMode     ;
    AOIOffsetX      =D.AOIOffsetX  ;
    AOIOffsetY      =D.AOIOffsetY  ;
    AOIWidth        =D.AOIWidth    ;
    AOIHeight       =D.AOIHeight   ;
    WhiteBalance    =D.WhiteBalance;
    
    BlackLevelEnable=D.BlackLevelEnable;
    BlackLevel      =D.BlackLevel      ;
    
    BalanceRatioR               =D.BalanceRatioR                ;
    BalanceRatioG               =D.BalanceRatioG                ;
    BalanceRatioB               =D.BalanceRatioB                ;
    BalanceColorTemperatureMode =D.BalanceColorTemperatureMode  ;

	ModeLogOut      = D.ModeLogOut;
    Cam.SetLogMode(ModeLogOut);
    
    SetTriggerMode((TriggerMode==MV_TRIGGER_MODE_OFF)?false:true);
    SetTriggerSource();
    SetExposure();
    SetGain();
    //SetBinningDecimation();
    SetReverse();
    SetAOI();
    SetBlackLevel();
    SetWhiteBalance();

    return true;
}


bool    CameraMVSGigE::PrepareCapture()
{
    return true;
}
bool    CameraMVSGigE::StartCapture()
{
    if(Cam.StartGrabbing()==0){
        return true;
    }
    return false;
}
bool    CameraMVSGigE::SetAutoRepeat(bool b)
{
    return true;
}
bool    CameraMVSGigE::HaltCapture()
{
    if(Cam.StopGrabbing()==0){
        return true;
    }
    return false;
}

bool    CameraMVSGigE::GetStatus(CameraScanInfo *Info)
{
    return true;
}
bool	CameraMVSGigE::StartCaptureContinuously(ImageBuffer *Buff[],int BufferDimCounts ,CameraScanInfo *Info)
{
    if(CamBuffStockedCount==0){
        return false;
    }

    GetImage(Buff ,BufferDimCounts);

    return true;
}
void	CameraMVSGigE::GetImage(ImageBuffer *Buff[3] ,int LayerNumb)
{
    MutexImageSize.lock();

    int iCamBuffWPoint=CamBuffWPoint-1;
    if(iCamBuffWPoint<0){
        iCamBuffWPoint=MaxCountCamBufferStack-1;
    }
    if(CamBuffRPoint!=iCamBuffWPoint){
        CamBuffRPoint=iCamBuffWPoint;
        CamBuffStockedCount=0;
    }

    CamBufferStack		*p=CamBuffDim[CamBuffRPoint];

    MV_CC_PIXEL_CONVERT_PARAM_EX stConvertParam = {0};       

    if(LayerNumb==3){
        stConvertParam.nWidth   = p->XLen;                 //ch:图像宽 | en:image width
        stConvertParam.nHeight  = p->YLen;               //ch:图像高 | en:image height
        stConvertParam.pSrcData = p->Data;                         //ch:输入数据缓存 | en:input data buffer
	    stConvertParam.nSrcDataLen = p->FrameSize;         //ch:输入数据大小 | en:input data size
        stConvertParam.enSrcPixelType = p->PixelFormat;    //ch:输入像素格式 | en:input pixel format
        stConvertParam.enDstPixelType = PixelType_Gvsp_RGB8_Packed;                         //ch:输出像素格式 | en:output pixel format
        stConvertParam.pDstBuffer = RGBBuff;                               //ch:输出数据缓存 | en:output data buffer
        stConvertParam.nDstBufferSize = XLen*YLen*4;                       //ch:输出缓存大小 | en:output buffer size

        int Ret=Cam.ConvertPixelType(&stConvertParam);
        if(Ret==MV_OK){
            BYTE    *s=RGBBuff;
            if(LayerNumb>=3){
                for(int y=0;y<YLen;y++){
                    BYTE    *dR=Buff[0]->GetY(y);
                    BYTE    *dG=Buff[1]->GetY(y);
                    BYTE    *dB=Buff[2]->GetY(y);
                    for(int x=0;x<XLen;x++){
                        *dR=*(s+0);
                        *dG=*(s+1);
                        *dB=*(s+2);
                        s+=3;
                        dR++;
                        dG++;
                        dB++;
                    }
                }
            }
        }
    }
    else if(LayerNumb==1){
        stConvertParam.nWidth   = p->XLen;                 //ch:图像宽 | en:image width
        stConvertParam.nHeight  = p->YLen;               //ch:图像高 | en:image height
        stConvertParam.pSrcData = p->Data;                         //ch:输入数据缓存 | en:input data buffer
        stConvertParam.nSrcDataLen = p->FrameSize;         //ch:输入数据大小 | en:input data size
        stConvertParam.enSrcPixelType = p->PixelFormat;    //ch:输入像素格式 | en:input pixel format
        stConvertParam.enDstPixelType = PixelType_Gvsp_Mono8;                         //ch:输出像素格式 | en:output pixel format
        stConvertParam.pDstBuffer = RGBBuff;                               //ch:输出数据缓存 | en:output data buffer
        stConvertParam.nDstBufferSize = XLen*YLen;                       //ch:输出缓存大小 | en:output buffer size
        int Ret=Cam.ConvertPixelType(&stConvertParam);
        if(Ret==MV_OK){
            BYTE    *s=RGBBuff;
            BYTE    *dR;
            for(int y=0;y<YLen;y++){
                dR=Buff[0]->GetY(y);
                for(int x=0;x<XLen;x++){
                    *dR=*s;
                    s++;
                    dR++;
                }
            }
        }
	}
    CamBuffRPoint++;
    if(CamBuffRPoint>=MaxCountCamBufferStack){
        CamBuffRPoint=0;
    }
    CamBuffStockedCount--;
    if(CamBuffStockedCount<0)
        CamBuffStockedCount=0;

    MutexImageSize.unlock();
}

void    CameraMVSGigE::TransmitDirectly(GUIDirectMessage *packet)
{
	CmdInputHIKRobotCamera *CmdInputHIKRobotCameraVar = dynamic_cast<CmdInputHIKRobotCamera *>(packet);
    if(CmdInputHIKRobotCameraVar!=NULL){      
        CmdInputHIKRobotCameraVar->Line0=GetLine0();
        return;
	}
	CmdOutputHIKRobotCamera *CmdOutputHIKRobotCameraVar = dynamic_cast<CmdOutputHIKRobotCamera *>(packet);
    if(CmdOutputHIKRobotCameraVar!=NULL){
        SetLine1(CmdOutputHIKRobotCameraVar->Line1);
        return;
	}
	CmdSetUserSelectHIKRobot *CmdSetUserSelectHIKRobotVar = dynamic_cast<CmdSetUserSelectHIKRobot *>(packet);
    if(CmdSetUserSelectHIKRobotVar!=NULL){
        SetUserSelect(CmdSetUserSelectHIKRobotVar->SelectNo);
        return;
	}
}


void    CameraMVSGigE::SpecifiedDirectly(SpecifiedBroadcaster *v)
{
	CloseApplicationSpecifiedBroadcaster *CloseApplicationSpecifiedBroadcasterVar = dynamic_cast<CloseApplicationSpecifiedBroadcaster *>(v);
    if(CloseApplicationSpecifiedBroadcasterVar!=NULL){
        HaltCapture();
        return;
	}
}

bool	CameraMVSGigE::Save(QIODevice *f)
{
	if(::Save(f,ExposureTime)==false)	        return false;
	if(::Save(f,Gain)==false)			        return false;
    if(::Save(f,FrameRate)==false)			    return false;
    if(::Save(f,bSoftWareTriggerCheck)==false)	return false;
    if(::Save(f,TriggerMode)==false)			return false;
    if(::Save(f,TriggerSource)==false)			return false;
    if(::Save(f,ExposureAuto)==false)	        return false;
    if(::Save(f,ExposureMode)==false)	        return false;
    if(::Save(f,BinningHMode)==false)	        return false;
    if(::Save(f,BinningVMode)==false)	        return false;
    if(::Save(f,DecimationH)==false)	        return false;
    if(::Save(f,DecimationV)==false)	        return false;

    if(::Save(f,ReverseX    )==false)	        return false;
    if(::Save(f,ReverseY    )==false)	        return false;

    if(::Save(f,AOIMode     )==false)	        return false;
    if(::Save(f,AOIOffsetX  )==false)	        return false;
    if(::Save(f,AOIOffsetY  )==false)	        return false;
    if(::Save(f,AOIWidth    )==false)	        return false;
    if(::Save(f,AOIHeight   )==false)	        return false;
    if(::Save(f,BlackLevelEnable)==false)       return false;
    if(::Save(f,BlackLevel      )==false)       return false;
    if(::Save(f,WhiteBalance)==false)           return false;

    if(::Save(f,BalanceRatioR               )==false)           return false;
    if(::Save(f,BalanceRatioG               )==false)           return false;
    if(::Save(f,BalanceRatioB               )==false)           return false;
    if(::Save(f,BalanceColorTemperatureMode )==false)           return false;

    if(::Save(f,ModeLogOut  )==false)           return false;
	return true;
}
bool	CameraMVSGigE::Load(QIODevice *f)
{
	if(::Load(f,ExposureTime)==false)	return false;
	if(::Load(f,Gain)==false)			return false;
    if(::Load(f,FrameRate)==false)			    return false;
    if(::Load(f,bSoftWareTriggerCheck)==false)	return false;
    if(::Load(f,TriggerMode)==false)			return false;
    if(::Load(f,TriggerSource)==false)			return false;
    if(::Load(f,ExposureAuto)==false)	        return false;
    if(::Load(f,ExposureMode)==false)	        return false;
    if(::Load(f,BinningHMode)==false)	        return false;
    if(::Load(f,BinningVMode)==false)	        return false;
    if(::Load(f,DecimationH)==false)	        return false;
    if(::Load(f,DecimationV)==false)	        return false;

    if(::Load(f,ReverseX    )==false)	        return false;
    if(::Load(f,ReverseY    )==false)	        return false;

    if(::Load(f,AOIMode     )==false)	        return false;
    if(::Load(f,AOIOffsetX  )==false)	        return false;
    if(::Load(f,AOIOffsetY  )==false)	        return false;
    if(::Load(f,AOIWidth    )==false)	        return false;
    if(::Load(f,AOIHeight   )==false)	        return false;

    int Ver=GetLoadedVersion();
    if(Ver>=2){
        if(::Load(f,BlackLevelEnable)==false)       return false;
        if(::Load(f,BlackLevel      )==false)       return false;
    }
    if(Ver>=3){
        if(::Load(f,WhiteBalance)==false)       return false;
    }
    if(Ver>=4){
        if(::Load(f,BalanceRatioR               )==false)           return false;
        if(::Load(f,BalanceRatioG               )==false)           return false;
        if(::Load(f,BalanceRatioB               )==false)           return false;
        if(::Load(f,BalanceColorTemperatureMode )==false)           return false;
    }
    if(Ver>=5){
        if(::Load(f,ModeLogOut  )==false)           return false;
    }
    else{
        ModeLogOut=false;
    }
    Cam.SetLogMode(ModeLogOut);

    bool    IsGrabbing=Cam.IsGrabbing();
    //for(int i=0;i<3;i++){
        if(IsGrabbing==true){
            Cam.StopGrabbing();
            Cam.ClearImageBuffer();
        }

        //GSleep(20);
        SetExposure();
        //GSleep(20);
        SetGain();
        //GSleep(20);
        SetFrameRate();
        //GSleep(20);
        //SetBinningDecimation();
        //GSleep(20);
        SetReverse();
        //SetAOI();
        //GSleep(100);
        SetBlackLevel();
        SetWhiteBalance();

        if(TriggerMode==MV_TRIGGER_MODE_OFF){
            SetTriggerSource();
            SetTriggerMode(false);
            SetTriggerSource();
        }
        else{
            SetTriggerSource();
            SetTriggerMode(true);
            SetTriggerSource();
        }
    //}
    QThread::msleep(500);

    Cam.ClearImageBuffer();

    MutexImageSize.lock();
    CamBuffRPoint=CamBuffWPoint;
    CamBuffStockedCount=0;
    MutexImageSize.unlock();

    if(IsGrabbing==true){ 
        Cam.StartGrabbing();
    }

	return true;
}

bool	CameraMVSGigE::ShowInfoNumber(QByteArray &RetInfo)
{
	SelectUserSetDialog D(this, RetInfo);
	if(D.exec()==true){
        RetInfo=D.RetCamData;
        return true;
	}
	return false;
}
bool	CameraMVSGigE::SetInfoNumber(QByteArray &Info)
{
    int nInfo=Info.toInt();
    if(nInfo>=1 && nInfo<=3){
        if(SetUserSelect(nInfo)==true){
            return true;
        }
    }
    return false;
}

// ch:获取触发模式 | en:Get Trigger Mode
bool CameraMVSGigE::GetTriggerMode(void)
{
    MVCC_ENUMVALUE stEnumValue = {0};

    int nRet = Cam.GetEnumValue("TriggerMode", &stEnumValue);
    if (MV_OK != nRet)
    {
        return false;
    }

    //TriggerMode = stEnumValue.nCurValue;
    if((unsigned int)MV_TRIGGER_MODE_ON == stEnumValue.nCurValue)
    {
        return true;
    }
    else
    {
        return false;
	}
}

// ch:设置触发模式 | en:Set Trigger Mode
bool CameraMVSGigE::SetTriggerMode(bool b)
{
    TriggerMode=(b==false)?MV_TRIGGER_MODE_OFF:MV_TRIGGER_MODE_ON;
    if(b==true){
       if(Cam.SetEnumValue("TriggerMode", (int)MV_TRIGGER_MODE_ON)==MV_OK){
           return true;
	   }
       else{
           return false;
	   }
    }
    else{
        if(Cam.SetEnumValue("TriggerMode", (int)MV_TRIGGER_MODE_OFF)==MV_OK){
           return true;
	   }
       else{
           return false;
	   }
    }
}

// ch:获取曝光时间 | en:Get Exposure Time
int CameraMVSGigE::GetExposureTime()
{
    MVCC_FLOATVALUE stFloatValue = {0};

    int nRet = Cam.GetFloatValue("ExposureTime", &stFloatValue);
    if (MV_OK != nRet)
    {
        return nRet;
    }

    ExposureTime= stFloatValue.fCurValue;

    return MV_OK;
}

// ch:设置曝光时间 | en:Set Exposure Time
int CameraMVSGigE::SetExposure()
{
    Cam.SetEnumValue("ExposureAuto", ExposureAuto);
    Cam.SetEnumValue("ExposureMode", ExposureMode);

    return Cam.SetFloatValue("ExposureTime", (float)ExposureTime);
}

// ch:获取增益 | en:Get Gain
int CameraMVSGigE::GetGain()
{
    MVCC_FLOATVALUE stFloatValue = {0};

    int nRet = Cam.GetFloatValue("Gain", &stFloatValue);
    if (MV_OK != nRet)
    {
        return nRet;
    }
    Gain = stFloatValue.fCurValue;

    return MV_OK;
}

// ch:设置增益 | en:Set Gain
int CameraMVSGigE::SetGain()
{
    // ch:设置增益前先把自动增益关闭，失败无需返回
    //en:Set Gain after Auto Gain is turned off, this failure does not need to return
    Cam.SetEnumValue("GainAuto", 0);

    return Cam.SetFloatValue("Gain", (float)Gain);
}

// ch:获取帧率 | en:Get Frame Rate
int CameraMVSGigE::GetFrameRate()
{
    MVCC_FLOATVALUE stFloatValue = {0};

    int nRet = Cam.GetFloatValue("ResultingFrameRate", &stFloatValue);
    if (MV_OK != nRet)
    {
        return nRet;
    }
    FrameRate = stFloatValue.fCurValue;

    return MV_OK;
}

// ch:设置帧率 | en:Set Frame Rate
int CameraMVSGigE::SetFrameRate()
{
    int nRet = Cam.SetBoolValue("AcquisitionFrameRateEnable", true);
    if (MV_OK != nRet)
    {
        return nRet;
    }

    //nRet = Cam.SetFloatValue("AcquisitionFrameRate", (float)FrameRate);
    return nRet;
}

// ch:获取触发源 | en:Get Trigger Source
int CameraMVSGigE::GetTriggerSource()
{
    MVCC_ENUMVALUE stEnumValue = {0};

    int nRet = Cam.GetEnumValue("TriggerSource", &stEnumValue);
    if (MV_OK != nRet)
    {
        return nRet;
    }

    if ((unsigned int)MV_TRIGGER_SOURCE_SOFTWARE == stEnumValue.nCurValue)
    {
        TriggerSource = 0;
    }
    else if(MV_TRIGGER_SOURCE_LINE0==stEnumValue.nCurValue){
        TriggerSource = 1;
    }
    else if(MV_TRIGGER_SOURCE_LINE2==stEnumValue.nCurValue){
        TriggerSource = 2;
    }
    else{
        TriggerSource = 0;
    }

    return MV_OK;
}

// ch:设置触发源 | en:Set Trigger Source
int CameraMVSGigE::SetTriggerSource()
{
    int nRet = MV_OK;
    if (TriggerMode==MV_TRIGGER_MODE_ON){
        nRet = Cam.SetEnumValue("TriggerSource", (int)TriggerSource);
        if (MV_OK != nRet){
            return nRet;
        }
    }
    else
    {
        nRet = Cam.SetEnumValue("TriggerSource", (int)MV_TRIGGER_SOURCE_SOFTWARE);
        if (MV_OK != nRet){
            return nRet;
        }
    }

    return nRet;
}

bool	CameraMVSGigE::SetUserSelect(int n)  //n=1:User1 ,n=2:User2 ,n=3:User3
{
	bool	IsGrabing = Cam.IsGrabbing();
    //if(IsGrabing==true){
        Cam.StopGrabbing();
	//}
    //GSleep(200);

	int	nRet = Cam.SetEnumValue("UserSetSelector", (int)n);
	if (MV_OK != nRet){
		RecoverFromError();
        nRet = Cam.SetEnumValue("UserSetSelector", (int)n);
        if (MV_OK != nRet){
		    return false;
        }
	}
	nRet = Cam.CommandExecute("UserSetLoad");
	if (MV_OK != nRet){
		RecoverFromError();
	    
        nRet = Cam.SetEnumValue("UserSetSelector", (int)n);
	    if (MV_OK != nRet){
	    	RecoverFromError();
            nRet = Cam.SetEnumValue("UserSetSelector", (int)n);
            if (MV_OK != nRet){
	    	    return false;
            }
	    }
        nRet = Cam.CommandExecute("UserSetLoad");
        if (MV_OK != nRet){
		    return false;
        }
	}
    bool    bn=GetTriggerMode();
    int     Sn=GetTriggerSource();

    GSleep(20);
    //if(IsGrabing==true){
        Cam.StartGrabbing();

        MutexImageSize.lock();
        CamBuffRPoint=CamBuffWPoint;
        CamBuffStockedCount=0;
        MutexImageSize.unlock();
        //}

    return true;
}


// 该接口只展示GetEnumEntrySymbolic接口的使用方法
int CameraMVSGigE::GetPixelFormat()
{
    MVCC_ENUMVALUE stEnumValue = {0};
    MVCC_ENUMENTRY stPixelFormatInfo = {0};

    int nRet = Cam.GetEnumValue("PixelFormat", &stEnumValue);
    if (MV_OK != nRet)
    {
        return nRet;
    }

    stPixelFormatInfo.nValue = stEnumValue.nCurValue;
    nRet = Cam.GetEnumEntrySymbolic("PixelFormat", &stPixelFormatInfo);
    if (MV_OK != nRet)
    {
        return nRet;
    }

    strcpy_s(m_chPixelFormat, MV_MAX_SYMBOLIC_LEN, stPixelFormatInfo.chSymbolic);

    return MV_OK;
}

bool	CameraMVSGigE::GetIntValue	 (const char* strKey ,int &CurrentValue ,int   &MaxValue ,int   &MinValue)
{
    MVCC_INTVALUE    IntValue;
    int Ret=Cam.GetIntValue(strKey, &IntValue);
    if(Ret==MV_OK){
        CurrentValue=IntValue.nCurValue;
        MaxValue    =IntValue.nMax;
        MinValue    =IntValue.nMin;
        return true;
    }
    return false;
}
bool	CameraMVSGigE::GetIntValue	 (const char* strKey ,int64 &CurrentValue ,int64 &MaxValue ,int64 &MinValue)
{
    MVCC_INTVALUE_EX    IntValue;
    int Ret=Cam.GetIntValue(strKey, &IntValue);
    if(Ret==MV_OK){
        CurrentValue=IntValue.nCurValue;
        MaxValue    =IntValue.nMax;
        MinValue    =IntValue.nMin;
        return true;
    }
    return false;
}
bool	CameraMVSGigE::GetfloatValue(const char* strKey ,float &CurrentValue ,float &MaxValue ,float &MinValue)
{
    MVCC_FLOATVALUE    FloatValue;
    int Ret=Cam.GetFloatValue(strKey, &FloatValue);
    if(Ret==MV_OK){
        CurrentValue=FloatValue.fCurValue;
        MaxValue    =FloatValue.fMax;
        MinValue    =FloatValue.fMin;
        return true;
    }
    return false;
}
bool	CameraMVSGigE::GetBoolValue (const char* strKey ,bool &CurrentValue )
{
    MVCC_FLOATVALUE    FloatValue;
    int Ret=Cam.GetBoolValue(strKey, &CurrentValue);
    if(Ret==MV_OK){
        return true;
    }
    return false;
}

bool	CameraMVSGigE::GetEnumValue (const char* strKey ,int &CurrentValue ,int EnumData[64],int &EnumCount)
{
    MVCC_ENUMVALUE    stParam;
    int Ret=Cam.GetEnumValue(strKey, &stParam);
    if(Ret==MV_OK){
        EnumCount=stParam.nSupportedNum;
        for(int i=0;i<EnumCount;i++){
            EnumData[i]=stParam.nSupportValue[i];
        }
        CurrentValue=stParam.nCurValue;
        return true;
    }
    return false;
}
bool	CameraMVSGigE::GetEnumSymblic (const char* strKey ,int EnumValue ,QString &Str)
{
    MVCC_ENUMENTRY	enumParam;
    memset(&enumParam, 0, sizeof(enumParam));
    enumParam.nValue=EnumValue;
    int Ret=Cam.GetEnumEntrySymbolic(strKey, &enumParam);
    if(Ret==MV_OK){
        Str=enumParam.chSymbolic;
        return true;
    }
    return false;
}


bool    CameraMVSGigE::SetBinningDecimation(void)
{
    bool    Ret=true;
    bool    IsGrabbing=Cam.IsGrabbing();
    if(IsGrabbing==true){
        Cam.StopGrabbing();
    }
    int nRet;
    nRet=Cam.SetIntValue("BinningHorizontal", BinningHMode);
    if(nRet!=MV_OK){
        Ret=false;
        goto    EndBinning;
    }
    nRet=Cam.SetIntValue("BinningVertical", BinningVMode);
    if(nRet!=MV_OK){
        Ret=false;
        goto    EndBinning;
    }
    nRet=Cam.SetIntValue("DecimationHorizontal", DecimationH);
    if(nRet!=MV_OK){
        Ret=false;
        goto    EndBinning;
    }
    nRet=Cam.SetIntValue("DecimationVertical", DecimationV);
    if(nRet!=MV_OK){
        Ret=false;
        goto    EndBinning;
    }
    int     Width ,Height;
    nRet=Cam.GetResolution(Width ,Height);
    if (MV_OK == nRet){
        ChangeInfo(Width ,Height);
    }
EndBinning:;

    if(IsGrabbing==true){
        Cam.StartGrabbing();
    }
    return Ret;
}

    
bool    CameraMVSGigE::SetReverse(void)
{
    int nRet;

    nRet = Cam.SetBoolValue("ReverseX", ReverseX);
    if (MV_OK != nRet)
    {
        return false;
    }
    nRet = Cam.SetBoolValue("ReverseY", ReverseY);
    if (MV_OK != nRet)
    {
        return false;
    }
    return true;
}

int CameraMVSGigE::SetWhiteBalance()
{
    int nRet = MV_OK;

    nRet = Cam.SetEnumValue("BalanceWhiteAuto", (int)WhiteBalance);
    if (MV_OK != nRet){
        return nRet;
    }

    if(WhiteBalance==0){
        nRet = Cam.SetEnumValue("BalanceRatioSelector", (int)0);
        if (MV_OK != nRet){
            return nRet;
        }
        nRet = Cam.SetIntValue("BalanceRatio", (unsigned int)BalanceRatioR);
        if (MV_OK != nRet){
            return nRet;
        }
        nRet = Cam.SetEnumValue("BalanceRatioSelector", (int)1);
        if (MV_OK != nRet){
            return nRet;
        }
        nRet = Cam.SetIntValue("BalanceRatio", (unsigned int)BalanceRatioG);
        if (MV_OK != nRet){
            return nRet;
        }
        nRet = Cam.SetEnumValue("BalanceRatioSelector", (int)2);
        if (MV_OK != nRet){
            return nRet;
        }
        nRet = Cam.SetIntValue("BalanceRatio", (unsigned int)BalanceRatioB);
        if (MV_OK != nRet){
            return nRet;
        }
    }
    else if(WhiteBalance==1)
    {
        nRet = Cam.SetEnumValue("BalanceColorTemperatureMode", (int)BalanceColorTemperatureMode);
        if (MV_OK != nRet){
            return nRet;
        }
	}

    return nRet;
}
  
bool    CameraMVSGigE::SetAOI(void)
{
    bool    IsGrabbing=Cam.IsGrabbing();
    if(IsGrabbing==true){
        Cam.StopGrabbing();
    }
    int     Ret;
    int     Width ,Height;
    Ret=Cam.GetResolution(Width ,Height);
    if (MV_OK != Ret){
        return false;
    }

    Cam.SetIntValue("OffsetX", 0u);
    Cam.SetIntValue("OffsetY", 0u);

    if(AOIWidth>0){
        Ret = Cam.SetIntValue("Width", AOIWidth);
        if (MV_OK != Ret){
            return false;
        }
    }
    if(AOIHeight>0){
        Ret = Cam.SetIntValue("Height", AOIHeight);
        if (MV_OK != Ret){
            return false;
        }
    }

    if(AOIOffsetX>0){
        Ret = Cam.SetIntValue("OffsetX", AOIOffsetX);
        if (MV_OK != Ret){
            return false;
        }
    }

    if(AOIOffsetY>0){
        Ret = Cam.SetIntValue("OffsetY", AOIOffsetY);
        if (MV_OK != Ret){
            return false;
        }
    }

    int MaxValue ,MinValue;
    bool    bRet = GetIntValue("Width", Width,MaxValue ,MinValue);
    if (bRet==false){
        return false;
    }
    bRet = GetIntValue("Height", Height,MaxValue ,MinValue);
    if (bRet==false){
        return false;
    }

    ChangeInfo(Width ,Height);

	CameraReqSystemChangeInfo caminfo;
	if(ReqSystemChange(caminfo)==true){
		if(GetPageNumb()==1){
			GetLayersBase()->ReallocXYPixels(caminfo.XLen,caminfo.YLen);
		}
		else{
			IntList PageList;
			GetParamGlobal()->GetPageListFromCameraNo(GetCamNo() ,PageList);
			for(IntClass *p=PageList.GetFirst();p!=NULL;p=p->GetNext()){
				int	Page = p->GetValue();
				for(int phase = 0;phase<GetPhaseNumb();phase++){
					GetLayersBase()->ReallocXYPixelsPage(phase,Page,caminfo.XLen,caminfo.YLen);
				}
			}
		}
	}

    if(IsGrabbing==true){
        Cam.StartGrabbing();
    }
    return true;
}

bool    CameraMVSGigE::SetBlackLevel(void)
{
    int nRet;
    nRet=Cam.SetBoolValue("BlackLevelEnable",BlackLevelEnable);
    if (MV_OK != nRet){
        return false;
    }
    if(BlackLevelEnable==true){
        //nRet=Cam.SetIntValue("BlackLevel",(int64)BlackLevel);
        nRet=Cam.SetIntValue("BlackLevel",(int64_t)BlackLevel);
        if (MV_OK != nRet){
            return false;
        }
    }
    return true;
}

bool    CameraMVSGigE::GetResolution(int &Width ,int &Height)
{
    int Ret=Cam.GetResolution(Width ,Height);
    if (MV_OK == Ret){
		return true;
    }
	return false;
}

/* ////////////////////////////////////////////////////////////////////////////////////////////////
 DLL FUNCTIONS
//////////////////////////////////////////////////////////////////////////////////////////////// */
DEFFUNCEX	WORD DLL_GetDLLType(void)
//	return	DLL type for CameraDLL
{
	return(DLLCameraMode);
}

DEFFUNCEX	bool _cdecl	DLL_GetName(QString &str)
//	return DLL-Name. 
{
	str=/**/"MVS Camera GigE";
	return(true);
}

DEFFUNCEX	WORD _cdecl	DLL_GetVersion(void)
//	return Camera DLL version
{
	return(Version_CameraMVSGigE);
}
DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

extern int cameraCallbackCount;

/*
   make
   */

DEFFUNCEX	CameraHandle *_cdecl	DLL_Initial(int CameraNoInThisComputer ,LayersBase *base,CameraReqInfo &CamInfo,const QString &CameraParameter)
//	Initialize Camera DLL. 
//		This function must create and open handle. 
//	return:		Camera handle(memory block)
//				if proocess fails, return 0
{
	static bool first = true;
	int ret;

	if(CameraNoInThisComputer==0){
		MV_CC_Initialize();
	}
	CameraMVSGigE	*v=new CameraMVSGigE(CameraNoInThisComputer,CameraParameter,base);
    if(v->Initial()==false){
        return NULL;
    }
	return v;
}

/*
   make
   */
DEFFUNCEX	bool _cdecl	DLL_Close(CameraHandle *handle)
//	Release handle and close DLL
//	if process fails, it returns false
{
	CameraMVSGigE	*BaslerSystemInst=(CameraMVSGigE	*)handle;
	if(BaslerSystemInst!=NULL){
		delete	BaslerSystemInst;
		BaslerSystemInst=NULL;
	}
	CMvCamera::FinalizeSDK();
	return(true);
}

DEFFUNCEX	bool _cdecl	DLL_Load(CameraHandle *handle ,QIODevice &str)
//	Load camera attribution(setting) information of handle
//	This function must load information from stream
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	bool	Ret=false;
	if(Px!=NULL){
		Ret=true;
		if(Px->Load(&str)==false)
			Ret=false;
	}
	return Ret;
}

DEFFUNCEX	bool _cdecl	DLL_Save(CameraHandle *handle ,QIODevice &str)
//	Save camera attribution(setting) information of handle
//	This function must save information to stream
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	bool	Ret=false;
	if(Px!=NULL){
		Ret=true;
		if(Px->Save(&str)==false)
			Ret=false;
	}
	return Ret;
}

DEFFUNCEX	bool	_cdecl	DLL_ChangeInfo(CameraHandle *handle ,CameraReqInfo &caminfo)
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	if(Px!=NULL){
		Px->ChangeInfo(caminfo.XLen ,caminfo.YLen);
	}

	return true;
}
DEFFUNCEX	bool	_cdecl	DLL_ReqSystemChange(CameraHandle *handle ,CameraReqSystemChangeInfo &caminfo)
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	if(Px!=NULL){
		Px->ReqSystemChange(caminfo);
	}

	return true;
}

DEFFUNCEX	bool _cdecl	DLL_ShowSetting(CameraHandle *handle, QWidget *parent)
//	This function shows dialog to set camera(handle) information
//	if dialog can't be shown, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	if(Px->ShowSetting()==true){
		return(true);
	}
	return(false);
}

DEFFUNCEX	bool	_cdecl	DLL_SetQuickProperty(CameraHandle *handle,CameraQuickProperty Attr, double RelativeValue)
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	//return Px->SetQuickProperty(Attr, RelativeValue);
	return true;
}


DEFFUNCEX	bool _cdecl	DLL_PrepareCapture(CameraHandle *handle,CameraScanInfo *Info)
//	prepare to capture
//	This function must return soon
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	return  Px->PrepareCapture();
}

DEFFUNCEX	bool _cdecl	DLL_StartCapture(CameraHandle *handle, CameraScanInfo *Info)
//	Start capruting. 
//	This function must return soon
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	return Px->StartCapture();
}

DEFFUNCEX	bool _cdecl	DLL_SetAutoRepeat(CameraHandle *handle ,bool RepeatON)
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	Px->SetAutoRepeat(RepeatON);
	return true;
}
/*
   make
   おそらくそのまま
   */
DEFFUNCEX	bool _cdecl	DLL_HaltCapture(CameraHandle *handle)
//	Halt to capture
//	This function must return soon
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;

	 Px->HaltCapture();
	return true;	//Px->_sapera->unlink();
}

DEFFUNCEX	int _cdecl	DLL_GetStatus(CameraHandle *handle,CameraScanInfo *Info)
//	Return camera status
//		return :	Bit0		1:Preparing for capturing
//					Bit1		1:Waiting for Frame(Line) trigger
//					Bit2		1:Transmitting image data by DMA
//					Bit3		1:Over-run error occured. Error bit must be kept till DLL_ClearError function
//					Bit4		1:Other error occured.  Error bit must be kept till DLL_ClearError function
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	if(Px->IsCaptured()==true){
        return 0;
    }
	return 2;
}

DEFFUNCEX	bool _cdecl	DLL_ClearError(CameraHandle *handle)
//	Clear error bit
//	This function must return soon
//	if process fails, it returns false
{
	return(true);
}

DEFFUNCEX	bool _cdecl	DLL_GetImage(CameraHandle *handle ,ImageBuffer *Buff[],int BufferDimCounts ,CameraScanInfo *Info)
//	Transmit image data to Image buffer
//	if process fails, it returns false
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	Px->GetImage(Buff,BufferDimCounts);
    return true;
}
DEFFUNCEX	void	_cdecl	DLL_TransmitDirectly(CameraHandle *handle ,GUIDirectMessage *packet)
//	Transmit
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	Px->TransmitDirectly(packet);
}
DEFFUNCEX	void	_cdecl	DLL_SpecifiedDirectly(CameraHandle *handle ,SpecifiedBroadcaster *v)
{
	CameraMVSGigE		*Px=(CameraMVSGigE *)handle;
	Px->SpecifiedDirectly(v);
}