#ifndef __DATASYNC_H__
#define __DATASYNC_H__

#include "../../SexyAppFramework/Common.h"

class DataReader
{
protected:
	FILE*					mFile;			//+0x4
	char*					mData;			//+0x8
	uint32_t			mDataLen;		//+0xC
	uint32_t			mDataPos;		//+0x10
	bool					mOwnData;		//+0x14

public:
	DataReader();
	virtual ~DataReader();

	bool					OpenFile(const std::string& theFileName);
	void					OpenMemory(const void* theData, uint32_t theDataLen, bool takeOwnership);
	void					Close();
	void					ReadBytes(void* theMem, uint32_t theNumBytes);
	void					Rewind(uint32_t theNumBytes);
	uint32_t			ReadLong();
	unsigned short			ReadShort();
	unsigned char			ReadByte();
	bool					ReadBool();
	float					ReadFloat();
	double					ReadDouble();
	void					ReadString(SexyString& theStr);
};
class DataReaderException : public std::exception
{
};

class DataWriter
{
protected:
	FILE*					mFile;			//+0x4
	char*					mData;			//+0x8
	uint32_t			mDataLen;		//+0xC
	uint32_t			mCapacity;		//+0x10

protected:
	void					EnsureCapacity(uint32_t theNumBytes);

public:
	DataWriter();
	virtual ~DataWriter();

	bool					OpenFile(const std::string& theFileName);
	void					OpenMemory(uint32_t theReserveAmount = 0x20);
	void					Close();
	void					WriteBytes(const void* theData, uint32_t theDataLen);
	void					WriteLong(uint32_t theLong);
	void					WriteShort(unsigned short theShort);
	void					WriteByte(unsigned char theChar);
	void					WriteBool(bool theBool);
	void					WriteFloat(float theFloat);
	void					WriteDouble(double theDouble);
	void					WriteString(const SexyString& theStr);
	inline void*			GetDataPtr() { return mData; }
	inline int				GetDataLen() { return mDataLen; }
};

typedef std::map<void*, int> PointerToIntMap;
typedef std::map<int, void*> IntToPointerMap;

class DataSync
{
protected:
	DataReader*				mReader;
	DataWriter*				mWriter;
	int						mVersion;
	PointerToIntMap			mPointerToIntMap;
	IntToPointerMap			mIntToPointerMap;
	std::vector<void**>		mPointerSyncList;
	int						mCurPointerIndex;

protected:
	void ResetPointerTable();
	void Reset();

public:
	DataSync(DataReader& theReader);
	DataSync(DataWriter& theWriter);
	virtual ~DataSync();

	inline void				SetReader(DataReader* theReader) { mReader = theReader; }
	inline void				SetWriter(DataWriter* theWriter) { mWriter = theWriter; }
	inline DataReader*		GetReader() { return mReader; }
	inline DataWriter*		GetWriter() { return mWriter; }
	void					SyncBytes(void* theData, uint32_t theDataLen);
	// The stored width is fixed, the variable can be any integer type
	template <class T> void	SyncLong(T& theNum) { if (mReader) theNum = (T)mReader->ReadLong(); else mWriter->WriteLong((uint32_t)theNum); }
	template <class T> void	SyncSLong(T& theNum) { if (mReader) theNum = (T)(int)mReader->ReadLong(); else mWriter->WriteLong((uint32_t)theNum); }
	template <class T> void	SyncShort(T& theNum) { if (mReader) theNum = (T)mReader->ReadShort(); else mWriter->WriteShort((unsigned short)theNum); }
	template <class T> void	SyncSShort(T& theNum) { if (mReader) theNum = (T)(short)mReader->ReadShort(); else mWriter->WriteShort((unsigned short)theNum); }
	template <class T> void	SyncByte(T& theChar) { if (mReader) theChar = (T)mReader->ReadByte(); else mWriter->WriteByte((unsigned char)theChar); }
	template <class T> void	SyncSByte(T& theChar) { if (mReader) theChar = (T)(signed char)mReader->ReadByte(); else mWriter->WriteByte((unsigned char)theChar); }
	void					SyncBool(bool& theBool);
	void					SyncFloat(float& theFloat);
	void					SyncDouble(double& theDouble);
	void					SyncString(SexyString& theStr);
	inline void				SetVersion(int theVersion) { mVersion = theVersion; }
	inline int				GetVersion() const { return mVersion; }
};

#endif