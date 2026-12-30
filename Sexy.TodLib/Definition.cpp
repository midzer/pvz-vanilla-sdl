#include "Trail.h"
#include <stddef.h>
#include "TodDebug.h"
#include "Definition.h"
#include <zlib.h>
#include "../PakLib/PakInterface.h"
#include "../SexyAppFramework/PerfTimer.h"
#include "../SexyAppFramework/XMLParser.h"

DefSymbol gTrailFlagDefSymbols[] = {  //0x69E150
    { 0, "Loops" },                 { -1, nullptr }
};
DefField gTrailDefFields[] = {  //0x69E160
    { "Image",              0x0,        offsetof(TrailDefinition, mImage),                       DefFieldType::DT_IMAGE,         nullptr },
    { "MaxPoints",          0x4,        offsetof(TrailDefinition, mMaxPoints),                   DefFieldType::DT_INT,           nullptr },
    { "MinPointDistance",   0x8,        offsetof(TrailDefinition, mMinPointDistance),            DefFieldType::DT_FLOAT,         nullptr },
    { "TrailFlags",         0xC,        offsetof(TrailDefinition, mTrailFlags),                  DefFieldType::DT_FLAGS,         gTrailFlagDefSymbols },
    { "WidthOverLength",    0x18,       offsetof(TrailDefinition, mWidthOverLength),             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "WidthOverTime",      0x20,       offsetof(TrailDefinition, mWidthOverTime),               DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "AlphaOverLength",    0x28,       offsetof(TrailDefinition, mAlphaOverLength),             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "AlphaOverTime",      0x30,       offsetof(TrailDefinition, mAlphaOverTime),               DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "TrailDuration",      0x10,       offsetof(TrailDefinition, mTrailDuration),               DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr }
};
DefMap gTrailDefMap = { gTrailDefFields, 0x38, sizeof(TrailDefinition), TrailDefinitionConstructor };  //0x69D98C

DefSymbol gParticleFlagSymbols[] = {  //0x69E290
    {  0, "RandomLaunchSpin" },     {  1, "AlignLaunchSpin" },  {  2, "AlignToPixel" },     {  4, "ParticleLoops" },    {  3, "SystemLoops" },
    {  5, "ParticlesDontFollow" },  {  6, "RandomStartTime" },  {  7, "DieIfOverloaded" },  {  8, "Additive" },         {  9, "FullScreen" },
    { 10, "SoftwareOnly" },         { 11, "HardwareOnly" },     { -1, nullptr }
};
DefSymbol gEmitterTypeSymbols[] = {  //0x69E260
    {  0, "Circle" },               {  1, "Box" },              {  2, "BoxPath" },          {  3, "CirclePath" },       {  4, "CircleEvenSpacing" },
    { -1, nullptr }
};
DefSymbol gParticleTypeSymbols[] = {  //0x69E200
    {  1, "Friction" },             {  2, "Acceleration" },     {  3, "Attractor" },        {  4, "MaxVelocity" },      {  5, "Velocity" },
    {  6, "Position" },             {  7, "SystemPosition" },   {  8, "GroundConstraint" }, {  9, "Shake" },            { 10, "Circle" },
    { 11, "Away" },                 { -1, nullptr }
};

DefField gParticleFieldDefFields[] = {  //0x69E2F8
    { "FieldType",          0x0,        offsetof(ParticleField, mFieldType),                     DefFieldType::DT_ENUM,          gParticleTypeSymbols },
    { "x",                  0x4,        offsetof(ParticleField, mX),                             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "y",                  0xC,        offsetof(ParticleField, mY),                             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr },
};
DefMap gParticleFieldDefMap = { gParticleFieldDefFields, 0x14, sizeof(ParticleField), ParticleFieldConstructor };  //0x69E338

DefField gEmitterDefFields[] = {  //0x69E350
    { "Image",              0x0,        offsetof(TodEmitterDefinition, mImage),                  DefFieldType::DT_IMAGE,         nullptr },
    { "ImageRow",           0x8,        offsetof(TodEmitterDefinition, mImageRow),               DefFieldType::DT_INT,           nullptr },
    { "ImageCol",           0x4,        offsetof(TodEmitterDefinition, mImageCol),               DefFieldType::DT_INT,           nullptr },
    { "ImageFrames",        0xC,        offsetof(TodEmitterDefinition, mImageFrames),            DefFieldType::DT_INT,           nullptr },
    { "Animated",           0x10,       offsetof(TodEmitterDefinition, mAnimated),               DefFieldType::DT_INT,           nullptr },
    { "ParticleFlags",      0x14,       offsetof(TodEmitterDefinition, mParticleFlags),          DefFieldType::DT_FLAGS,         gParticleFlagSymbols },
    { "EmitterType",        0x18,       offsetof(TodEmitterDefinition, mEmitterType),            DefFieldType::DT_ENUM,          gEmitterTypeSymbols },
    { "Name",               0x1C,       offsetof(TodEmitterDefinition, mName),                   DefFieldType::DT_STRING,        nullptr },
    { "SystemDuration",     0x24,       offsetof(TodEmitterDefinition, mSystemDuration),         DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "OnDuration",         0x20,       offsetof(TodEmitterDefinition, mOnDuration),             DefFieldType::DT_STRING,        nullptr },
    { "CrossFadeDuration",  0x2C,       offsetof(TodEmitterDefinition, mCrossFadeDuration),      DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SpawnRate",          0x34,       offsetof(TodEmitterDefinition, mSpawnRate),              DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SpawnMinActive",     0x3C,       offsetof(TodEmitterDefinition, mSpawnMinActive),         DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SpawnMaxActive",     0x44,       offsetof(TodEmitterDefinition, mSpawnMaxActive),         DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SpawnMaxLaunched",   0x4C,       offsetof(TodEmitterDefinition, mSpawnMaxLaunched),       DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterRadius",      0x54,       offsetof(TodEmitterDefinition, mEmitterRadius),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterOffsetX",     0x5C,       offsetof(TodEmitterDefinition, mEmitterOffsetX),         DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterOffsetY",     0x64,       offsetof(TodEmitterDefinition, mEmitterOffsetY),         DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterBoxX",        0x6C,       offsetof(TodEmitterDefinition, mEmitterBoxX),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterBoxY",        0x74,       offsetof(TodEmitterDefinition, mEmitterBoxY),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterPath",        0x8C,       offsetof(TodEmitterDefinition, mEmitterPath),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterSkewX",       0x7C,       offsetof(TodEmitterDefinition, mEmitterSkewX),           DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "EmitterSkewY",       0x84,       offsetof(TodEmitterDefinition, mEmitterSkewY),           DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleDuration",   0x94,       offsetof(TodEmitterDefinition, mParticleDuration),       DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SystemRed",          0xAC,       offsetof(TodEmitterDefinition, mSystemRed),              DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SystemGreen",        0xB4,       offsetof(TodEmitterDefinition, mSystemGreen),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SystemBlue",         0xBC,       offsetof(TodEmitterDefinition, mSystemBlue),             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SystemAlpha",        0xC4,       offsetof(TodEmitterDefinition, mSystemAlpha),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "SystemBrightness",   0xCC,       offsetof(TodEmitterDefinition, mSystemBrightness),       DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "LaunchSpeed",        0x9C,       offsetof(TodEmitterDefinition, mLaunchSpeed),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "LaunchAngle",        0xA4,       offsetof(TodEmitterDefinition, mLaunchAngle),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "Field",              0xD4,       offsetof(TodEmitterDefinition, mParticleFields),         DefFieldType::DT_ARRAY,         &gParticleFieldDefMap },
    { "SystemField",        0xDC,       offsetof(TodEmitterDefinition, mSystemFields),           DefFieldType::DT_ARRAY,         &gParticleFieldDefMap },
    { "ParticleRed",        0xE4,       offsetof(TodEmitterDefinition, mParticleRed),            DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleGreen",      0xEC,       offsetof(TodEmitterDefinition, mParticleGreen),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleBlue",       0xF4,       offsetof(TodEmitterDefinition, mParticleBlue),           DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleAlpha",      0xFC,       offsetof(TodEmitterDefinition, mParticleAlpha),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleBrightness", 0x104,      offsetof(TodEmitterDefinition, mParticleBrightness),     DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleSpinAngle",  0x10C,      offsetof(TodEmitterDefinition, mParticleSpinAngle),      DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleSpinSpeed",  0x114,      offsetof(TodEmitterDefinition, mParticleSpinSpeed),      DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleScale",      0x11C,      offsetof(TodEmitterDefinition, mParticleScale),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ParticleStretch",    0x124,      offsetof(TodEmitterDefinition, mParticleStretch),        DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "CollisionReflect",   0x12C,      offsetof(TodEmitterDefinition, mCollisionReflect),       DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "CollisionSpin",      0x134,      offsetof(TodEmitterDefinition, mCollisionSpin),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ClipTop",            0x13C,      offsetof(TodEmitterDefinition, mClipTop),                DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ClipBottom",         0x144,      offsetof(TodEmitterDefinition, mClipBottom),             DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ClipLeft",           0x14C,      offsetof(TodEmitterDefinition, mClipLeft),               DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "ClipRight",          0x154,      offsetof(TodEmitterDefinition, mClipRight),              DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "AnimationRate",      0x15C,      offsetof(TodEmitterDefinition, mAnimationRate),          DefFieldType::DT_TRACK_FLOAT,   nullptr },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr },
};
DefMap gEmitterDefMap = { gEmitterDefFields, 0x164, sizeof(TodEmitterDefinition), TodEmitterDefinitionConstructor };  //0x69E344

DefField gParticleDefFields[] = {  //0x69E670
    { "Emitter",            0x0,        offsetof(TodParticleDefinition, mEmitterDefs),           DefFieldType::DT_ARRAY,         &gEmitterDefMap },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr }
};
DefMap gParticleDefMap = { gParticleDefFields, 0x8, sizeof(TodParticleDefinition), TodParticleDefinitionConstructor };  //0x69E690

DefField gReanimatorTransformDefFields[] = {  //0x69F088
    { "x",                  0x0,        offsetof(ReanimatorTransform, mTransX),                  DefFieldType::DT_FLOAT,         nullptr },
    { "y",                  0x4,        offsetof(ReanimatorTransform, mTransY),                  DefFieldType::DT_FLOAT,         nullptr },
    { "kx",                 0x8,        offsetof(ReanimatorTransform, mSkewX),                   DefFieldType::DT_FLOAT,         nullptr },
    { "kx",                 0xC,        offsetof(ReanimatorTransform, mSkewY),                   DefFieldType::DT_FLOAT,         nullptr },
    { "sx",                 0x10,       offsetof(ReanimatorTransform, mScaleX),                  DefFieldType::DT_FLOAT,         nullptr },
    { "sx",                 0x14,       offsetof(ReanimatorTransform, mScaleY),                  DefFieldType::DT_FLOAT,         nullptr },
    { "f",                  0x18,       offsetof(ReanimatorTransform, mFrame),                   DefFieldType::DT_FLOAT,         nullptr },
    { "a",                  0x1C,       offsetof(ReanimatorTransform, mAlpha),                   DefFieldType::DT_FLOAT,         nullptr },
    { "i",                  0x20,       offsetof(ReanimatorTransform, mImage),                   DefFieldType::DT_IMAGE,         nullptr },
    { "font",               0x24,       offsetof(ReanimatorTransform, mFont),                    DefFieldType::DT_FONT,          nullptr },
    { "text",               0x28,       offsetof(ReanimatorTransform, mText),                    DefFieldType::DT_STRING,        nullptr },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr }
};
DefMap gReanimatorTransformDefMap = { gReanimatorTransformDefFields, 0x2C, sizeof(ReanimatorTransform), nullptr };  //0x69F07C

DefField gReanimatorTrackDefFields[] = {  //0x69F148
    { "name",               0x0,        offsetof(ReanimatorTrack, mName),                        DefFieldType::DT_STRING,        nullptr },
    { "t",                  0x4,        offsetof(ReanimatorTrack, mTransforms),                  DefFieldType::DT_ARRAY,         &gReanimatorTransformDefMap },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr }
};
DefMap gReanimatorTrackDefMap = { gReanimatorTrackDefFields, 0xC, sizeof(ReanimatorTrack), ReanimatorTrackConstructor };  //0x69F178

DefField gReanimatorDefFields[] = {
    { "track",              0x0,        offsetof(ReanimatorDefinition, mTracks),                 DefFieldType::DT_ARRAY,         &gReanimatorTrackDefMap },
    { "fps",                0x8,        offsetof(ReanimatorDefinition, mFPS),                    DefFieldType::DT_FLOAT,         nullptr },
    { "",                   0x0,        0, DefFieldType::DT_INVALID,       nullptr }
};  //0x69F184
DefMap gReanimatorDefMap = { gReanimatorDefFields, 0x10, sizeof(ReanimatorDefinition), ReanimatorDefinitionConstructor };  //0x69F1B4

static DefLoadResPath gDefLoadResPaths[4] = { {"IMAGE_", ""}, {"IMAGE_", "particles\\"}, {"IMAGE_REANIM_", "reanim\\"}, {"IMAGE_REANIM_", "images\\"} };  //0x6A1A48

//0x5155A0
void* ParticleFieldConstructor(void* thePointer)
{
    if (thePointer)
    {
        ((ParticleField*)thePointer)->mX.mNodes = nullptr;
        ((ParticleField*)thePointer)->mX.mCountNodes = 0;
        ((ParticleField*)thePointer)->mY.mNodes = nullptr;
        ((ParticleField*)thePointer)->mY.mCountNodes = 0;
        ((ParticleField*)thePointer)->mFieldType = ParticleFieldType::FIELD_INVALID;
    }
    return thePointer;
}

//0x5155C0
void* TodEmitterDefinitionConstructor(void* thePointer)
{
    if (thePointer)
    {
        memset(thePointer, NULL, sizeof(TodEmitterDefinition));
        ((TodEmitterDefinition*)thePointer)->mImageFrames = 1;
        ((TodEmitterDefinition*)thePointer)->mEmitterType = EmitterType::EMITTER_BOX;
        ((TodEmitterDefinition*)thePointer)->mName = "";
        ((TodEmitterDefinition*)thePointer)->mOnDuration = "";
        ((TodEmitterDefinition*)thePointer)->mImageRow = 0;
        ((TodEmitterDefinition*)thePointer)->mImageCol = 0;
        ((TodEmitterDefinition*)thePointer)->mAnimated = 0;
        ((TodEmitterDefinition*)thePointer)->mImage = nullptr;
    }
    return thePointer;
}

//0x515620
void* TodParticleDefinitionConstructor(void* thePointer)
{
    if (thePointer)
    {
        ((TodParticleDefinition*)thePointer)->mEmitterDefs = nullptr;
        ((TodParticleDefinition*)thePointer)->mEmitterDefCount = 0;
    }
    return thePointer;
}

void* TrailDefinitionConstructor(void* thePointer)
{
    if (thePointer)
    {
        memset(thePointer, 0, sizeof(TrailDefinition));
        ((TrailDefinition*)thePointer)->mMinPointDistance = 1.0f;
        ((TrailDefinition*)thePointer)->mMaxPoints = 2;
        ((TrailDefinition*)thePointer)->mTrailFlags = 0U;
        ((TrailDefinition*)thePointer)->mImage = nullptr;
    }
    return thePointer;
}

//0x471570
void* ReanimatorTransformConstructor(void* thePointer)
{
    if (thePointer)
    {
        ((ReanimatorTransform*)thePointer)->mTransX = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mTransY = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mSkewX = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mSkewY = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mScaleX = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mScaleY = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mFrame = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mAlpha = DEFAULT_FIELD_PLACEHOLDER;
        ((ReanimatorTransform*)thePointer)->mImage = nullptr;
        ((ReanimatorTransform*)thePointer)->mFont = nullptr;
        ((ReanimatorTransform*)thePointer)->mText = "";
    }
    return thePointer;
}

//0x4715B0
void* ReanimatorTrackConstructor(void* thePointer)
{
    if (thePointer)
    {
        ((ReanimatorTrack*)thePointer)->mName = "";
        ((ReanimatorTrack*)thePointer)->mTransforms = nullptr;
        ((ReanimatorTrack*)thePointer)->mTransformCount = 0;
    }
    return thePointer;
}

//0x4715D0
void* ReanimatorDefinitionConstructor(void* thePointer)
{
    if (thePointer)
    {
        ((ReanimatorDefinition*)thePointer)->mTracks = nullptr;
        ((ReanimatorDefinition*)thePointer)->mTrackCount = 0;
        ((ReanimatorDefinition*)thePointer)->mFPS = 12.0f;
        ((ReanimatorDefinition*)thePointer)->mReanimAtlas = nullptr;
    }
    return thePointer;
}

void* DefinitionAlloc(int theSize)
{
    void* aPtr = operator new[](theSize);
    TOD_ASSERT(aPtr);
    memset(aPtr, 0, theSize);
    return aPtr;
}

//0x443BE0
bool DefinitionLoadImage(Image** theImage, const SexyString& theName)
{
    // 当贴图文件路径不存在时，无须获取贴图
    if (theName.size() == 0)
    {
        *theImage = nullptr;
        return true;
    }

    // 尝试借助资源管理器，从 XML 中加载贴图
    Image* anImage = (Image*)gSexyAppBase->mResourceManager->LoadImage(theName);
    if (anImage)
    {
        *theImage = anImage;
        return true;
    }

    // 从可能的贴图路径中手动加载贴图
    for (const DefLoadResPath& aLoadResPath : gDefLoadResPaths)
    {
        int aNameLen = theName.size();
        int aPrefixLen = strlen(aLoadResPath.mPrefix);
        if (aPrefixLen < aNameLen)
        {
            SexyString aPathToTry = aLoadResPath.mDirectory + theName.substr(aPrefixLen, aNameLen);
            SharedImageRef aImageRef = gSexyAppBase->GetSharedImage(aPathToTry);
            if ((Image*)aImageRef != nullptr)
            {
                TodHesitationTrace("Load Image '%s'", theName.c_str());
                TodAddImageToMap(&aImageRef, theName);
                TodMarkImageForSanding((Image*)aImageRef);
                *theImage = (Image*)aImageRef;
                return true;
            }
        }
    }
    return false;
}

//0x443F60
bool DefinitionLoadFont(Font** theFont, const SexyString& theName)
{
    Font* aFont = gSexyAppBase->mResourceManager->LoadFont(SexyStringToString(theName));
    *theFont = aFont;
    return aFont != nullptr;
}

bool DefinitionLoadXML(const SexyString& theFileName, DefMap* theDefMap, void* theDefinition)
{
    return DefinitionCompileAndLoad(theFileName, theDefMap, theDefinition);
}

// Everything in a compiled file is stored the way a 32-bit build has it in memory
static void ReadMem(const uchar*& theReadPtr, void* theDest, size_t theSize)
{
    memcpy(theDest, theReadPtr, theSize);
    theReadPtr += theSize;
}

// Copies the plain values of a definition. Whatever is a pointer follows later in the file, see DefMapReadFromCache
static void DefMapReadValues(const uchar* theSource, DefMap* theDefMap, void* theDefinition)
{
    if (theDefMap->mConstructorFunc)
        theDefMap->mConstructorFunc(theDefinition);

    for (DefField* aField = theDefMap->mMapFields; *aField->mFieldName != ' '; aField++)
    {
        const uchar* aSource = theSource + aField->mFieldOffset;
        uchar* aDest = (uchar*)theDefinition + aField->mMemoryOffset;
        switch (aField->mFieldType)
        {
        case DefFieldType::DT_INT:
        case DefFieldType::DT_FLOAT:
        case DefFieldType::DT_ENUM:
        case DefFieldType::DT_FLAGS:
            memcpy(aDest, aSource, 4);
            break;
        case DefFieldType::DT_VECTOR2:
            memcpy(aDest, aSource, 8);
            break;
        case DefFieldType::DT_ARRAY:
            memcpy(&((DefinitionArrayDef*)aDest)->mArrayCount, aSource + 4, 4);
            break;
        default:
            break;
        }
    }
}

//0x444020
bool DefReadFromCacheArray(const uchar*& theReadPtr, DefinitionArrayDef* theArray, DefMap* theDefMap)
{
    int aDefSize;
    ReadMem(theReadPtr, &aDefSize, sizeof(int));
    if (aDefSize != theDefMap->mDefSize)
    {
        TodTrace("cache has old def: array size");
        return false;
    }
    if (theArray->mArrayCount == 0)
        return true;

    uchar* aData = (uchar*)DefinitionAlloc(theDefMap->mMemorySize * theArray->mArrayCount);
    theArray->mArrayData = aData;
    for (int i = 0; i < theArray->mArrayCount; i++)
        DefMapReadValues(theReadPtr + aDefSize * i, theDefMap, aData + theDefMap->mMemorySize * i);
    theReadPtr += aDefSize * theArray->mArrayCount;

    for (int i = 0; i < theArray->mArrayCount; i++)
        if (!DefMapReadFromCache(theReadPtr, theDefMap, aData + theDefMap->mMemorySize * i))
            return false;
    return true;
}

//0x4440B0
bool DefReadFromCacheFloatTrack(const uchar*& theReadPtr, FloatParameterTrack* theTrack)
{
    int& aCountNodes = theTrack->mCountNodes;
    ReadMem(theReadPtr, &aCountNodes, sizeof(int));
    if (aCountNodes > 0)
    {
        int aSize = aCountNodes * sizeof(FloatParameterTrackNode);
        FloatParameterTrackNode* aPtr = (FloatParameterTrackNode*)DefinitionAlloc(aSize);
        theTrack->mNodes = aPtr;
        ReadMem(theReadPtr, aPtr, aSize);
    }
    return true;
}

//0x444110
bool DefReadFromCacheString(const uchar*& theReadPtr, char** theString)
{
    int aLen;
    ReadMem(theReadPtr, &aLen, sizeof(int));
    TOD_ASSERT(aLen >= 0 && aLen <= 100000);
    if (aLen == 0)
        *theString = (char*)"";
    else
    {
        char* aPtr = (char*)DefinitionAlloc(aLen + 1);
        *theString = aPtr;
        ReadMem(theReadPtr, aPtr, aLen);
        aPtr[aLen] = '\0';
    }
    return true;
}

//0x444180
bool DefReadFromCacheImage(const uchar*& theReadPtr, Image** theImage)
{
    int aLen;
    ReadMem(theReadPtr, &aLen, sizeof(int));  // 读取贴图标签字符数组的长度
    std::string aImageName((const char*)theReadPtr, aLen);
    theReadPtr += aLen;

    *theImage = nullptr;
    return aImageName.empty() || DefinitionLoadImage(theImage, aImageName);
}

//0x444220
bool DefReadFromCacheFont(const uchar*& theReadPtr, Font** theFont)
{
    int aLen;
    ReadMem(theReadPtr, &aLen, sizeof(int));  // 读取字体标签字符数组的长度
    std::string aFontName((const char*)theReadPtr, aLen);
    theReadPtr += aLen;

    *theFont = nullptr;
    return aFontName.empty() || DefinitionLoadFont(theFont, aFontName);
}

//0x4442C0
bool DefMapReadFromCache(const uchar*& theReadPtr, DefMap* theDefMap, void* theDefinition)
{
    // 分别确认每一个成员变量，并修复其中的指针类型和标志类型的变量
    for (DefField* aField = theDefMap->mMapFields; *aField->mFieldName != '\0'; aField++)
    {
        bool aSucceed = true;
        void* aDest = (uchar*)theDefinition + aField->mMemoryOffset;  // 指向该成员变量的指针
        switch (aField->mFieldType)
        {
        case DefFieldType::DT_STRING:
            aSucceed = DefReadFromCacheString(theReadPtr, (char**)aDest);
            break;
        case DefFieldType::DT_ARRAY:
            aSucceed = DefReadFromCacheArray(theReadPtr, (DefinitionArrayDef*)aDest, (DefMap*)aField->mExtraData);
            break;
        case DefFieldType::DT_IMAGE:
            aSucceed = DefReadFromCacheImage(theReadPtr, (Image**)aDest);
            break;
        case DefFieldType::DT_FONT:
            aSucceed = DefReadFromCacheFont(theReadPtr, (Font**)aDest);
            break;
        case DefFieldType::DT_TRACK_FLOAT:
            aSucceed = DefReadFromCacheFloatTrack(theReadPtr, (FloatParameterTrack*)aDest);
            break;
        default:
            break;
        }

        if (!aSucceed)
            return false;
    }
    return true;
}

//0x444380
uint DefinitionCalcHashSymbolMap(int aSchemaHash, DefSymbol* theSymbolMap)
{
    while (theSymbolMap->mSymbolName != nullptr)
    {
        aSchemaHash = crc32(aSchemaHash, (const Bytef*)theSymbolMap->mSymbolName, strlen(theSymbolMap->mSymbolName));
        aSchemaHash = crc32(aSchemaHash, (const Bytef*)&theSymbolMap->mSymbolValue, sizeof(int));
        theSymbolMap++;
    }
    return aSchemaHash;
}

//0x4443D0
uint DefinitionCalcHashDefMap(int aSchemaHash, DefMap* theDefMap, TodList<DefMap*>& theProgressMaps)
{
    for (TodListNode<DefMap*>* aNode = theProgressMaps.mHead; aNode != nullptr; aNode = aNode->mNext)
        if (aNode->mValue == theDefMap)
            return aSchemaHash;
    theProgressMaps.AddTail(theDefMap);

    aSchemaHash = crc32(aSchemaHash, (Bytef*)&theDefMap->mDefSize, sizeof(int));
    for (DefField* aField = theDefMap->mMapFields; *aField->mFieldName != '\0'; aField++)
    {
        aSchemaHash = crc32(aSchemaHash, (Bytef*)&aField->mFieldType, sizeof(DefFieldType));
        aSchemaHash = crc32(aSchemaHash, (Bytef*)&aField->mFieldOffset, sizeof(int));
        switch (aField->mFieldType)
        {
        case DefFieldType::DT_ENUM:
        case DefFieldType::DT_FLAGS:
            aSchemaHash = DefinitionCalcHashSymbolMap(aSchemaHash, (DefSymbol*)aField->mExtraData);
            break;
        case DefFieldType::DT_ARRAY:
            aSchemaHash = DefinitionCalcHashDefMap(aSchemaHash, (DefMap*)aField->mExtraData, theProgressMaps);
            break;
        default:
            break;
        }
    }
    return aSchemaHash;
}

//0x444490
uint DefinitionCalcHash(DefMap* theDefMap)
{
    TodList<DefMap*> aProgressMaps;
    uint aResult = DefinitionCalcHashDefMap(crc32(0L, Z_NULL, 0) + 1, theDefMap, aProgressMaps);
    aProgressMaps.RemoveAll();
    return aResult;
}

//0x444500 : UnCompress(&theUncompressedSize, theCompressedBufferSize, esi = *theCompressedBuffer)
void* DefinitionUncompressCompiledBuffer(void* theCompressedBuffer, size_t theCompressedBufferSize, size_t& theUncompressedSize, const SexyString& theCompiledFilePath)
{
    // theCompressedBuffer 的前两个四字节存有特殊数据，此处检测其长度是否足够 8 字节（即 2 个四字节）
    if (theCompressedBufferSize < 8)
    {
        TodTrace("Compile def too small: %s\n", theCompiledFilePath.c_str());
        return nullptr;
    }
    // 将 theCompressedBuffer 的前两个四字节视为一个 CompressedDefinitionHeader
    CompressedDefinitionHeader* aHeader = (CompressedDefinitionHeader*)theCompressedBuffer;
    if (aHeader->mCookie != 0xDEADFED4L)
    {
        TodTrace("Compiled fire cookie wrong: %s\n", theCompiledFilePath.c_str());
        return nullptr;
    }
    Bytef* aUncompressedBuffer = (Bytef*)DefinitionAlloc(aHeader->mUncompressedSize);
    uLongf aSize = aHeader->mUncompressedSize;
    const Bytef* aSrc = (const Bytef*)theCompressedBuffer + sizeof(CompressedDefinitionHeader);
    int aResult = uncompress(aUncompressedBuffer, &aSize, aSrc, theCompressedBufferSize - sizeof(CompressedDefinitionHeader));
    if (aResult != Z_OK || aSize != aHeader->mUncompressedSize)
    {
        TodTrace("Compiled file is damaged: %s\n", theCompiledFilePath.c_str());
        delete[] aUncompressedBuffer;
        return nullptr;
    }
    theUncompressedSize = aSize;
    return aUncompressedBuffer;
}

//0x444560 : (void* def, *defMap, eax = string& compiledFilePath)  //esp -= 8
bool DefinitionReadCompiledFile(const SexyString& theCompiledFilePath, DefMap* theDefMap, void* theDefinition)
{
    PerfTimer aTimer;
    aTimer.Start();
    PFILE* pFile = p_fopen(theCompiledFilePath.c_str(), _S("rb"));
    if (pFile)
    {
        p_fseek(pFile, 0, 2);  // Move the pointer to the read location to the end of the file
        size_t aCompressedSize = p_ftell(pFile);  // The offset obtained at this time is the size of the entire file
        p_fseek(pFile, 0, 0);  // Then move the pointer to the read position back to the beginning of the file
        void* aCompressedBuffer = DefinitionAlloc(aCompressedSize);
        // Read the file, and determine whether the actual read size is the complete file size, if it is not equal, it is determined that the read failed
        bool aReadCompressedFailed = p_fread(aCompressedBuffer, sizeof(char), aCompressedSize, pFile) != aCompressedSize;
        p_fclose(pFile);  // Close the resource file stream and free up the memory occupied by pFile
        if (aReadCompressedFailed)  // Determine whether the reading is successful
        {
            TodTrace(_S("Failed to read compiled file: %s\n"), theCompiledFilePath.c_str());
            delete[] (uchar*)aCompressedBuffer;
        }
        else
        {
            size_t aUncompressedSize;
            void* aUncompressedBuffer = DefinitionUncompressCompiledBuffer(aCompressedBuffer, aCompressedSize, aUncompressedSize, theCompiledFilePath);
            delete[] (uchar*)aCompressedBuffer;
            if (aUncompressedBuffer)
            {
                uint aDefHash = DefinitionCalcHash(theDefMap);  // Calculate the CRC check value, which will be used to detect the integrity of the data
                if (aUncompressedSize < theDefMap->mDefSize + sizeof(uint))  // Detect whether the length of the decompressed data is sufficient for the length of "define data + a check value to record data"
                    TodTrace(_S("Compiled file size too small: %s\n"), theCompiledFilePath.c_str());
                else
                {
                    // A pointer to copy a copy of the decompressed data is used to move when reading, and the original pointer will be used to calculate the size of the read area and delete[] operations in the future.
                    const uchar* aBufferPtr = (const uchar*)aUncompressedBuffer;
                    uint aCashHash;
                    ReadMem(aBufferPtr, &aCashHash, sizeof(uint));  //Read the CRC check value of the record
                    if (aCashHash != aDefHash)  // Determine whether the check value is consistent, if it is inconsistent, the data is wrong
                        TodTrace(_S("Compiled file schema wrong: %s\n"), theCompiledFilePath.c_str());
                    else
                    {
                        // ☆ Officially started reading definition data ☆
                        // First the plain values, then everything that is behind a pointer
                        DefMapReadValues(aBufferPtr, theDefMap, theDefinition);
                        aBufferPtr += theDefMap->mDefSize;
                        bool aResult = DefMapReadFromCache(aBufferPtr, theDefMap, theDefinition);
                        size_t aReadMemSize = aBufferPtr - (const uchar*)aUncompressedBuffer;
                        delete[] (uchar*)aUncompressedBuffer;
                        if (aResult && aReadMemSize != aUncompressedSize)
                            TodTrace(_S("Compiled file wrong size: %s\n"), theCompiledFilePath.c_str());
                        return aResult;
                    }
                }
            }
            delete[] (uchar*)aUncompressedBuffer;
        }
    }
    return false;
}

//0x444770
SexyString DefinitionGetCompiledFilePathFromXMLFilePath(const SexyString& theXMLFilePath)
{
    return _S("compiled\\") + theXMLFilePath + _S(".compiled");
}

//0x4447F0
bool DefinitionCompileAndLoad(const SexyString& theXMLFilePath, DefMap* theDefMap, void* theDefinition)
{
    SexyString aCompiledFilePath = DefinitionGetCompiledFilePathFromXMLFilePath(theXMLFilePath);
    if (DefinitionReadCompiledFile(aCompiledFilePath, theDefMap, theDefinition))
        return true;

    TodErrorMessageBox(StrFormat("missing resource %s", aCompiledFilePath.c_str()).c_str(), "Error");
    exit(0);
}

//0x4448E0
float FloatTrackEvaluate(FloatParameterTrack& theTrack, float theTimeValue, float theInterp)
{
    if (theTrack.mCountNodes == 0)
        return 0.0f;

    if (theTimeValue < theTrack.mNodes[0].mTime)  // 如果当前时间小于第一个节点的开始时间
        return TodCurveEvaluate(theInterp, theTrack.mNodes[0].mLowValue, theTrack.mNodes[0].mHighValue, theTrack.mNodes[0].mDistribution);

    for (int i = 1; i < theTrack.mCountNodes; i++)
    {
        FloatParameterTrackNode* aNodeNxt = &theTrack.mNodes[i];
        if (theTimeValue <= aNodeNxt->mTime)  // 寻找首个开始时间大于当前时间的节点
        {
            FloatParameterTrackNode* aNodeCur = &theTrack.mNodes[i - 1];
            // 计算当前时间在〔当前节点至下一节点〕的过程中的进度
            float aTimeFraction = (theTimeValue - aNodeCur->mTime) / (aNodeNxt->mTime - aNodeCur->mTime);
            float aLeftValue = TodCurveEvaluate(theInterp, aNodeCur->mLowValue, aNodeCur->mHighValue, aNodeCur->mDistribution);
            float aRightValue = TodCurveEvaluate(theInterp, aNodeNxt->mLowValue, aNodeNxt->mHighValue, aNodeNxt->mDistribution);
            return TodCurveEvaluate(aTimeFraction, aLeftValue, aRightValue, aNodeCur->mCurveType);
        }
    }

    FloatParameterTrackNode* aLastNode = &theTrack.mNodes[theTrack.mCountNodes - 1];  // 如果当前时间大于最后一个节点的开始时间
    return TodCurveEvaluate(theInterp, aLastNode->mLowValue, aLastNode->mHighValue, aLastNode->mDistribution);
}

//0x4449F0
void FloatTrackSetDefault(FloatParameterTrack& theTrack, float theValue)
{
    if (theTrack.mNodes == nullptr && theValue != 0.0f)  // 确保该参数轨道无节点（未被赋值过）且给定的默认值不为 0
    {
        theTrack.mCountNodes = 1;  // 默认参数轨道有且仅有 1 个节点
        FloatParameterTrackNode* aNode = (FloatParameterTrackNode*)DefinitionAlloc(sizeof(FloatParameterTrackNode));
        theTrack.mNodes = aNode;
        aNode->mTime = 0.0f;
        aNode->mLowValue = theValue;
        aNode->mHighValue = theValue;
        aNode->mCurveType = TodCurves::CURVE_CONSTANT;
        aNode->mDistribution = TodCurves::CURVE_LINEAR;
    }
}

bool FloatTrackIsSet(const FloatParameterTrack& theTrack)
{
	return theTrack.mCountNodes != 0 && theTrack.mNodes[0].mCurveType != TodCurves::CURVE_CONSTANT;
}

bool FloatTrackIsConstantZero(FloatParameterTrack& theTrack)
{
    // 当轨道无节点，或仅存在一个节点且该节点的最大、最小值均为 0 时，认为该轨道上的值恒为零
    return theTrack.mCountNodes == 0 || (theTrack.mCountNodes == 1 && theTrack.mNodes[0].mLowValue == 0.0f && theTrack.mNodes[0].mHighValue == 0.0f);
}

//0x5167F0
float FloatTrackEvaluateFromLastTime(FloatParameterTrack& theTrack, float theTimeValue, float theInterp)
{
    return theTimeValue < 0.0f ? 0.0f : FloatTrackEvaluate(theTrack, theTimeValue, theInterp);
}

//0x444A50
void DefinitionFreeArrayField(DefinitionArrayDef* theArray, DefMap* theDefMap)
{
    for (int i = 0; i < theArray->mArrayCount; i++)
        DefinitionFreeMap(theDefMap, (uchar*)theArray->mArrayData + theDefMap->mMemorySize * i);  // 最后一个参数表示 pData[i]
    delete[] (uchar*)theArray->mArrayData;
    theArray->mArrayData = nullptr;
}

//0x444A90
void DefinitionFreeMap(DefMap* theDefMap, void* theDefinition)
{
    // 根据 theDefMap 遍历 theDefinition 的每个成员变量
    for (DefField* aField = theDefMap->mMapFields; *aField->mFieldName != '\0'; aField++)
    {
        void* aVar = (uchar*)theDefinition + aField->mMemoryOffset;  // 指向该成员变量的指针
        switch (aField->mFieldType)
        {
        case DefFieldType::DT_STRING:
            if (**(char**)aVar != '\0')
                delete[] *(char**)aVar;  // 释放字符数组
            *(char**)aVar = nullptr;
            break;
        case DefFieldType::DT_ARRAY:
            DefinitionFreeArrayField((DefinitionArrayDef*)aVar, (DefMap*)aField->mExtraData);
            break;
        case DefFieldType::DT_TRACK_FLOAT:
            if (((FloatParameterTrack*)aVar)->mCountNodes != 0)
                delete[]((FloatParameterTrack*)aVar)->mNodes;  // 释放浮点参数轨道的节点
            ((FloatParameterTrack*)aVar)->mNodes = nullptr;
            break;
        default:
            break;
        }
    }
}