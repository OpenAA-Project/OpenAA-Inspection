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

#include "XTypeDef.h"
#include "XLanguageStockerLoader.h"
#include "XGeneralFunc.h"
#include "XLanguageClass.h"
#include <QTextCodec>
#include <QTableWidget>
#include <QTabWidget>
#include <QComboBox>

//------------------------------------------------------------

static	QTextCodec	*FindCodecByNameInsensitive(const char *Name)
{
	if(Name==NULL || Name[0]==0){
		return NULL;
	}
	QTextCodec	*Codec=QTextCodec::codecForName(Name);
	if(Codec!=NULL){
		return Codec;
	}
	QList<QByteArray>	L=QTextCodec::availableCodecs();
	for(int i=0;i<L.count();i++){
		if(L.value(i).compare(Name, Qt::CaseInsensitive)==0){
			return QTextCodec::codecForName(L.value(i));
		}
	}
	return NULL;
}

static	QString	DecodeWithFallback(const char *Str, QTextCodec *preferredCodec)
{
	if(Str==NULL || Str[0]==0){
		return QString();
	}
	int	Len=(int)strlen(Str);

	bool	HasNonAscii=false;
	for(int i=0;i<Len;i++){
		if(((unsigned char)Str[i])>=0x80){
			HasNonAscii=true;
			break;
		}
	}
	if(HasNonAscii==false){
		return QString::fromLatin1(Str, Len);
	}

	QTextCodec	*Utf8Codec=QTextCodec::codecForName("UTF-8");
	QTextCodec	*SjisCodec=QTextCodec::codecForName("Shift-JIS");

	if(Utf8Codec!=NULL){
		QTextCodec::ConverterState	Utf8State;
		QString	Utf8Str=Utf8Codec->toUnicode(Str, Len, &Utf8State);
		if(Utf8State.invalidChars==0 && Utf8State.remainingChars==0){
			return Utf8Str;
		}
	}

	if(preferredCodec!=NULL){
		bool	IsUtf8Preferred=(preferredCodec->name().compare("UTF-8", Qt::CaseInsensitive)==0);
		if(IsUtf8Preferred==false){
			return preferredCodec->toUnicode(Str, Len);
		}
	}
	if(SjisCodec!=NULL){
		return SjisCodec->toUnicode(Str, Len);
	}
	return QString::fromLocal8Bit(Str, Len);
}

//------------------------------------------------------------

LanguagePackage::LanguageComponent::CompString::~CompString(void)
{
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;
	
		Str=NULL;
		AllocStrCount=0;
	}
}

void	LanguagePackage::LanguageComponent::CompString::AllocStr(int count)
{
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;
	
		Str=NULL;
		AllocStrCount=0;
	}
	AllocStrCount=count;
	Str=new char *[AllocStrCount];
	for(int i=0;i<AllocStrCount;i++){
		Str[i]=NULL;
	}
}

void	LanguagePackage::LanguageComponent::CompString::SetStr(int n ,char *s)
{
	if(n<AllocStrCount){
		if(Str[n]!=NULL){
			delete	[]Str[n];
		}
		Str[n]=new char[strlen(s)+1];
		strcpy(Str[n],s);
	}
}

bool	LanguagePackage::LanguageComponent::CompString::Save(QIODevice *f)
{
	int32	Ver=1;
	
	if(::Save(f,Ver)==false){
		return false;
	}
	if(::Save(f,FileID)==false){
		return false;
	}
	if(::Save(f,ID)==false){
		return false;
	}
	if(::Save(f,AllocStrCount)==false){
		return false;
	}
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			if(Str[i]==NULL){
				return false;
			}
			if(::Save(f,Str[i],strlen(Str[i])+1)==false){
				return false;
			}
		}
	}
	return true;
}

bool	LanguagePackage::LanguageComponent::CompString::Load(QIODevice *f)
{
	int32	Ver;
	
	if(::Load(f,Ver)==false){
		return false;
	}
	if(::Load(f,FileID)==false){
		return false;
	}
	if(::Load(f,ID)==false){
		return false;
	}
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;
		Str=NULL;
	}
	if(::Load(f,AllocStrCount)==false){
		return false;
	}
	Str=new char *[AllocStrCount];
	for(int i=0;i<AllocStrCount;i++){
		Str[i]=NULL;
	}
	for(int i=0;i<AllocStrCount;i++){
		char	Buff[16384];
		int64	Len;
		if(::Load(f,Buff,Len,sizeof(Buff))==false){
			return false;
		}
		Str[i]=new char[strlen(Buff)+2];
		strcpy(Str[i],Buff);
	}
	return true;
}

//------------------------------------------------------------

			
LanguagePackage::LanguageComponent::UIString::UIString(void)
{	
	UIClassName		=NULL;
	ClassTypeName	=NULL;
	ControlName		=NULL;
	PropertyName	=NULL;

	Str=NULL;	
	AllocStrCount=0;	
}


LanguagePackage::LanguageComponent::UIString::~UIString(void)
{
	if(UIClassName!=NULL){
		delete	[]UIClassName;
		UIClassName		=NULL;
	}
	if(ClassTypeName!=NULL){
		delete	[]ClassTypeName;
		ClassTypeName	=NULL;
	}
	if(ControlName!=NULL){
		delete	[]ControlName;
		ControlName		=NULL;
	}
	if(PropertyName!=NULL){
		delete	[]PropertyName;
		PropertyName	=NULL;
	}

	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;

		Str=NULL;
		AllocStrCount=0;
	}
}

void	LanguagePackage::LanguageComponent::UIString::SetName(	 char *_UIClassName
																,char *_ClassTypeName
																,char *_ControlName
																,char *_PropertyName)
{
	if(UIClassName!=NULL){
		delete	[]UIClassName;
		UIClassName		=NULL;
	}
	if(ClassTypeName!=NULL){
		delete	[]ClassTypeName;
		ClassTypeName	=NULL;
	}
	if(ControlName!=NULL){
		delete	[]ControlName;
		ControlName		=NULL;
	}
	if(PropertyName!=NULL){
		delete	[]PropertyName;
		PropertyName	=NULL;
	}
	UIClassName		=new char[strlen(_UIClassName)+1];
	strcpy(UIClassName,_UIClassName);

	ClassTypeName	=new char[strlen(_ClassTypeName)+1];
	strcpy(ClassTypeName,_ClassTypeName);

	ControlName		=new char[strlen(_ControlName)+1];
	strcpy(ControlName,_ControlName);

	PropertyName	=new char[strlen(_PropertyName)+1];
	strcpy(PropertyName,_PropertyName);
}

void	LanguagePackage::LanguageComponent::UIString::AllocStr(int count)
{
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;
	
		Str=NULL;
		AllocStrCount=0;
	}
	AllocStrCount=count;
	Str=new char *[AllocStrCount];
	for(int i=0;i<AllocStrCount;i++){
		Str[i]=NULL;
	}
}

void	LanguagePackage::LanguageComponent::UIString::SetStr(int n ,char *s)
{
	if(n<AllocStrCount){
		if(Str[n]!=NULL){
			delete	[]Str[n];
		}
		Str[n]=new char[strlen(s)+1];
		strcpy(Str[n],s);
	}
}


bool	LanguagePackage::LanguageComponent::UIString::Save(QIODevice *f)
{
	int32	Ver=1;
	
	if(::Save(f,Ver)==false){
		return false;
	}
	if(UIClassName!=NULL){
		if(::Save(f,UIClassName,strlen(UIClassName)+1)==false){
			return false;
		}
	}
	else{
		return false;
	}
	if(ClassTypeName!=NULL){
		if(::Save(f,ClassTypeName,strlen(ClassTypeName)+1)==false){
			return false;
		}
	}
	else{
		return false;
	}
	if(ControlName!=NULL){
		if(::Save(f,ControlName,strlen(ControlName)+1)==false){
			return false;
		}
	}
	else{
		return false;
	}
	if(PropertyName!=NULL){
		if(::Save(f,PropertyName,strlen(PropertyName)+1)==false){
			return false;
		}
	}
	else{
		return false;
	}

	if(::Save(f,AllocStrCount)==false){
		return false;
	}
	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			if(Str[i]==NULL){
				return false;
			}
			if(::Save(f,Str[i],strlen(Str[i])+1)==false){
				return false;
			}
		}
	}
	return true;
}

bool	LanguagePackage::LanguageComponent::UIString::Load(QIODevice *f)
{
	int32	Ver;
	
	if(::Load(f,Ver)==false){
		return false;
	}
	char	Buff[16384];
	int64	Len;

	if(UIClassName!=NULL){
		delete	[]UIClassName;
		UIClassName		=NULL;
	}
	if(ClassTypeName!=NULL){
		delete	[]ClassTypeName;
		ClassTypeName	=NULL;
	}
	if(ControlName!=NULL){
		delete	[]ControlName;
		ControlName		=NULL;
	}
	if(PropertyName!=NULL){
		delete	[]PropertyName;
		PropertyName	=NULL;
	}

	if(::Load(f,Buff,Len,sizeof(Buff))==false){
		return false;
	}
	UIClassName	=new char[strlen(Buff)+2];
	strcpy(UIClassName,Buff);

	if(::Load(f,Buff,Len,sizeof(Buff))==false){
		return false;
	}
	ClassTypeName	=new char[strlen(Buff)+2];
	strcpy(ClassTypeName,Buff);

	if(::Load(f,Buff,Len,sizeof(Buff))==false){
		return false;
	}
	ControlName	=new char[strlen(Buff)+2];
	strcpy(ControlName,Buff);

	if(::Load(f,Buff,Len,sizeof(Buff))==false){
		return false;
	}
	PropertyName	=new char[strlen(Buff)+2];
	strcpy(PropertyName,Buff);

	if(Str!=NULL){
		for(int i=0;i<AllocStrCount;i++){
			delete	[]Str[i];
		}
		delete	[]Str;
		Str=NULL;
	}
	if(::Load(f,AllocStrCount)==false){
		return false;
	}
	Str=new char *[AllocStrCount];
	for(int i=0;i<AllocStrCount;i++){
		Str[i]=NULL;
	}
	for(int i=0;i<AllocStrCount;i++){
		if(::Load(f,Buff,Len,sizeof(Buff)-1)==false){
			return false;
		}
		Str[i]=new char[strlen(Buff)+2];
		strcpy(Str[i],Buff);
	}
	return true;
}

//------------------------------------------------------------

QString	LanguagePackage::LanguageComponent::GetString(int FileID ,int LID)
{
	for(CompString *a=CompStringContainer.GetFirst();a!=NULL;a=a->GetNext()){
		if(a->FileID==FileID && a->ID==LID){
			if(a->Str==NULL || a->AllocStrCount<=0){
				return /**/"";
			}
			int	Lang=Parent->LanguageCode;
			if(0<=Lang && Lang<a->AllocStrCount && a->Str[Lang]!=NULL && a->Str[Lang][0]!=0){
				return DecodeWithFallback(a->Str[Lang], Parent->CurrentCodec);
			}
			if(a->Str[0]!=NULL){
				return DecodeWithFallback(a->Str[0], Parent->FirstCodec);
			}
			return /**/"";
		}
	}
	return /**/"";
}

void	LanguagePackage::LanguageComponent::SetUIInner(QWidget *W ,const QString &UIClassName ,const QString &ObjName)
{
	char		*Str;
	QTextCodec	*UsedCodec;

	for(UIString *a=UIStringContainer.GetFirst();a!=NULL;a=a->GetNext()){
		if(UIClassName==a->UIClassName && ObjName==a->ControlName){
			if(a->Str==NULL || a->AllocStrCount<=0){
				continue;
			}
			int	Lang=Parent->GetLanguageCode();
			Str=NULL;
			UsedCodec=Parent->CurrentCodec;
			if(0<=Lang && Lang<a->AllocStrCount && a->Str[Lang]!=NULL && a->Str[Lang][0]!=0){
				Str=a->Str[Lang];
			}
			else if(a->Str[0]!=NULL){
				Str=a->Str[0];
				UsedCodec=Parent->FirstCodec;
			}
			if(Str==NULL){
				continue;
			}

			QString	HStr	=DecodeWithFallback(Str, UsedCodec);
			QString	FirstStr=DecodeWithFallback(a->Str[0], Parent->FirstCodec);

			if(strlen(a->PropertyName)!=0){
				QTableWidget	*TableW=dynamic_cast<QTableWidget *>(W);
				if(TableW!=NULL){
					for(int j=0;j<TableW->columnCount();j++){
						QTableWidgetItem	*f=TableW->horizontalHeaderItem(j);
						if(f!=NULL){
							if(f->text()==FirstStr){
								f->setText(HStr);
								f->setStatusTip(/**/"Languaged");
							}
						}
					}
					for(int j=0;j<TableW->rowCount();j++){
						QTableWidgetItem	*f=TableW->verticalHeaderItem(j);
						if(f!=NULL){
							if(f->text()==FirstStr){
								f->setText(HStr);
								f->setStatusTip(/**/"Languaged");
							}
						}
					}
				}
				else{
					QComboBox	*ComboW=dynamic_cast<QComboBox *>(W);
					if(ComboW!=NULL){
						for(int j=0;j<ComboW->count();j++){
							if(ComboW->itemText(j)==FirstStr){
								ComboW->setItemText(j, HStr);
							}
						}
					}
					else{
						W->setProperty(a->PropertyName, HStr);
						W->setStatusTip(/**/"Languaged");
					}
				}
			}
			else{
				if(W->parentWidget()!=NULL){
					QTabWidget	*ETab=dynamic_cast<QTabWidget *>(W->parentWidget()->parentWidget());
					if(ETab!=NULL){
						for(int j=0;j<ETab->count();j++){
							QWidget	*C=ETab->widget(j);
							QString	TbName=C->objectName();
							if(TbName==QString::fromLatin1(a->ControlName)){
								ETab->setTabText(j, HStr);
								break;
							}
						}
					}
				}
			}
		}
	}
	QObjectList WList=W->children ();
	for(int i=0;i<WList.count();i++){
		QWidget	*w=dynamic_cast<QWidget	*>(WList.value(i));
		if(w!=NULL){
			SetUIInner(w ,UIClassName,w->objectName());
		}
	}
}

void	LanguagePackage::LanguageComponent::Add(LanguagePackage::LanguageComponent::CompString *h)
{
	CompStringContainer.AppendList(h);
}

void	LanguagePackage::LanguageComponent::Add(LanguagePackage::LanguageComponent::UIString *h)
{
	UIStringContainer.AppendList(h);
}

bool	LanguagePackage::LanguageComponent::Save(QIODevice *f)
{
	int32	Ver=1;

	if(::Save(f,Ver)==false){
		return false;
	}
	if(::Save(f,IDName)==false){
		return false;
	}
	if(CompStringContainer.Save(f)==false){
		return false;
	}
	if(UIStringContainer.Save(f)==false){
		return false;
	}
	return true;
}
bool	LanguagePackage::LanguageComponent::Load(QIODevice *f)
{
	int32	Ver;

	if(::Load(f,Ver)==false){
		return false;
	}
	if(::Load(f,IDName)==false){
		return false;
	}
	if(CompStringContainer.Load(f)==false){
		return false;
	}
	if(UIStringContainer.Load(f)==false){
		return false;
	}
	return true;
}

//------------------------------------------------------------

LanguagePackage::CodecList::~CodecList(void)
{
	if(CodecStr!=NULL){
		delete	[]CodecStr;
		CodecStr=NULL;
	}
	CurrentCodec=NULL;
}
bool	LanguagePackage::CodecList::Save(QIODevice *f)
{
	if(CodecStr!=NULL){
		if(::Save(f,CodecStr,strlen(CodecStr)+1)==false){
			return false;
		}
	}
	return true;
}

bool	LanguagePackage::CodecList::Load(QIODevice *f)
{
	char	Buff[16384];
	int64	Len;

	if(::Load(f,Buff,Len,sizeof(Buff))==false){
		return false;
	}
	if(CodecStr!=NULL){
		delete	[]CodecStr;
	}
	CodecStr=new char[strlen(Buff)+2];
	strcpy(CodecStr,Buff);
	
	CurrentCodec=FindCodecByNameInsensitive(Buff);

	return true;
}

//------------------------------------------------------------

LanguagePackage::LanguagePackage(void)
	:LanguageComponents(this)
{
	FirstCodec		=NULL;
	CurrentCodec	=NULL;

	LastLanguageCode=-1;
	LanguageCode	=0;	//0～

	CodecPushedCount		=0;
#if	QT_VERSION<0x050000
	DefaultCodecCString		=QTextCodec::codecForCStrings ();
	DefaultCodecLocale		=QTextCodec::codecForLocale ();
	DefaultCodecTr			=QTextCodec::codecForTr ();
#else
	DefaultCodecCString = QTextCodec::codecForLocale();
	DefaultCodecLocale	= QTextCodec::codecForLocale();
	DefaultCodecTr		= QTextCodec::codecForLocale();
#endif

	CurrentCodecCString		=NULL;
	CurrentCodecLocale		=NULL;
	CurrentCodecTr			=NULL;
}
LanguagePackage::~LanguagePackage(void)
{
	LanguageComponents	.RemoveAll();
	CodecStocker		.RemoveAll();
	FirstCodec		=NULL;
	CurrentCodec	=NULL;
}

void	LanguagePackage::Clear(void)
{
	LanguageComponents	.RemoveAll();
	CodecStocker		.RemoveAll();
	FirstCodec		=NULL;
	CurrentCodec	=NULL;
	LastLanguageCode=-1;
}

bool	LanguagePackage::SetLanguage(int LangCode)
{
	if(LanguageCode!=LangCode || CurrentCodec==NULL){
		LanguageCode=LangCode;
		return InitialCodec();
	}
	return true;
}
void	LanguagePackage::AddLanguageCodec(char *s)
{
	CodecList	*c=new CodecList();
	c->CodecStr=new char[strlen(s)+1];
	strcpy(c->CodecStr,s);
	c->CurrentCodec=FindCodecByNameInsensitive(s);
	CodecStocker.AppendList(c);
}

void	LanguagePackage::AddComponent(LanguagePackage::LanguageComponent *DestL)
{
	LanguageComponents.AppendList(DestL);
}

bool	LanguagePackage::SaveSolution(QIODevice *f)
{
	int32	Ver=1;

	if(::Save(f,Ver)==false){
		return false;
	}
	if(LanguageComponents.Save(f)==false){
		return false;
	}
	if(CodecStocker.Save(f)==false){
		return false;
	}
	return true;
}

bool	LanguagePackage::LoadSolution(QIODevice *f)
{
	int32	Ver=1;

	if(::Load(f,Ver)==false){
		return false;
	}
	if(LanguageComponents.Load(f)==false){
		return false;
	}
	if(CodecStocker.Load(f)==false){
		return false;
	}
	LanguageCode	=0;
	LastLanguageCode=-1;
	if(InitialCodec()==false){
		return false;
	}
	return true;
}

bool	LanguagePackage::LoadSolutionFromFile(const QString &LNGFileName)
{
	QFile	File(LNGFileName);
	if(File.open(QIODevice::ReadOnly)==true){
		return LoadSolution(&File);
	}
	return false;
}

LanguagePackage::LanguageComponent	*LanguagePackage::GetComponent(const QString &idName)
{
	for(LanguageComponent *a=LanguageComponents.GetFirst();a!=NULL;a=a->GetNext()){
		if(a->IDName==idName){
			return a;
		}
	}
	return NULL;
}

bool	LanguagePackage::InitialCodec(void)
{
	if(LastLanguageCode!=LanguageCode || CurrentCodec==NULL){
		if(LanguageCode<0 || LanguageCode>=CodecStocker.GetCount()){
			return false;
		}
		CodecList	*FirstC		=CodecStocker[0];
		CodecList	*CurrentC	=CodecStocker[LanguageCode];
		if(FirstC==NULL || CurrentC==NULL){
			return false;
		}
		if(FirstC->CurrentCodec==NULL){
			FirstC->CurrentCodec=FindCodecByNameInsensitive(FirstC->CodecStr);
		}
		if(CurrentC->CurrentCodec==NULL){
			CurrentC->CurrentCodec=FindCodecByNameInsensitive(CurrentC->CodecStr);
		}
		FirstCodec	= FirstC	->CurrentCodec;
		CurrentCodec= CurrentC	->CurrentCodec;

		if(CurrentCodec!=NULL){
#if	QT_VERSION<0x050000
			QTextCodec::setCodecForCStrings(CurrentCodec);
			QTextCodec::setCodecForLocale (CurrentCodec);
			QTextCodec::setCodecForTr (CurrentCodec);
#else
			QTextCodec::setCodecForLocale(CurrentCodec);
#endif
			LastLanguageCode=LanguageCode;
		}
		else{
			return false;
		}
	}
	return true;
}

void	LanguagePackage::SetDefaultCodec(void)
{
	if(CodecPushedCount==0){
#if	QT_VERSION<0x050000
		CurrentCodecCString	=QTextCodec::codecForCStrings();
		CurrentCodecLocale	=QTextCodec::codecForLocale();
		CurrentCodecTr		=QTextCodec::codecForTr();
#else
		CurrentCodecCString = QTextCodec::codecForLocale();
		CurrentCodecLocale	= QTextCodec::codecForLocale();
		CurrentCodecTr		= QTextCodec::codecForLocale();
#endif

#if	QT_VERSION<0x050000
		QTextCodec::setCodecForCStrings	(DefaultCodecCString);
		QTextCodec::setCodecForLocale	(DefaultCodecLocale);
		QTextCodec::setCodecForTr		(DefaultCodecTr);
#else
		QTextCodec::setCodecForLocale(DefaultCodecLocale);
#endif
	}
	CodecPushedCount++;
}

void	LanguagePackage::RestoreCodec(void)
{
	if(CodecPushedCount==1){
#if	QT_VERSION<0x050000
		QTextCodec::setCodecForCStrings	(CurrentCodecCString);
		QTextCodec::setCodecForLocale	(CurrentCodecLocale);
		QTextCodec::setCodecForTr		(CurrentCodecTr);
#else
		QTextCodec::setCodecForLocale(CurrentCodecLocale);
#endif
	}
	CodecPushedCount--;
}