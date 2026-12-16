//
//  vas_fir_read.c
//  vas_binaural~
//
//  Created by Thomas Resch on 18.02.21.
//  Copyright © 2021 Intrinsic Audio. All rights reserved.
//

#include "vas_fir_read.h"

extern vas_fir_list IRs;

#ifdef VAS_USE_LIBMYSOFA

int vas_fir_read_sofa_0Degrees(char *fullpath, float *leftIR, float *rightIR)
{
    int err = -1;
#ifdef VAS_USE_LIBMYSOFA
    struct MYSOFA_EASY *hrtf = NULL;
    int filterLength;
    hrtf = mysofa_open(fullpath, 44100, &filterLength, &err);
    
    leftIR = vas_mem_alloc(sizeof(float) * filterLength);
    rightIR = vas_mem_alloc(sizeof(float) * filterLength);

    float leftDelay;          // unit is sec.
    float rightDelay;         // unit is sec.
             
    mysofa_getfilter_float(hrtf , 0, 0, 0, leftIR, rightIR, &leftDelay, &rightDelay);
   
    mysofa_close(hrtf);
#endif
    return err;
}
#endif

void vas_fir_read_singleImpulseFromFloatArray(vas_fir *x, char *name, float *left, float *right, float length, int segmentSize, int offset, int end)
{
    int ele = 0;
    int azi = 0;

    // A missing Pd array or an offset at/after the end would initialize a
    // zero-length filter (numberOfSegments 0/0, zero-sized segment buffers) and
    // still set the init flag - the DSP then convolves through garbage pointers.
    if(!left || !right || length <= 0)
    {
#if defined(MAXMSPSDK) || defined(PUREDATA)
        post("vas_fir: %s: no IR data, filter unchanged", name);
#endif
        return;
    }

    if(offset >= length)
    {
#if defined(MAXMSPSDK) || defined(PUREDATA)
        post("vas_fir: %s: offset %d beyond IR length %d, filter unchanged", name, offset, (int)length);
#endif
        return;
    }

    if(vas_fir_getInitFlag(x))
    {
        vas_fir_list_removeNode1(&IRs, x); // by engine, not by path: a sharer's path is the owner's
#if defined(MAXMSPSDK) || defined(PUREDATA)
        post("vas_fir: %s: replacing previous filter", x->metaData.fullPath);
#endif
    }
        
    vas_fir *existingFilter = vas_fir_list_find1(&IRs, name, segmentSize, offset, end);
    
    if(existingFilter != NULL)
    {
        size_t size = strlen(existingFilter->metaData.fullPath);
        vas_mem_free(x->metaData.fullPath);
        x->metaData.fullPath = vas_mem_alloc(size + 1); // include the null terminator
        strcpy(x->metaData.fullPath, existingFilter->metaData.fullPath);
        vas_fir_prepareChannelsWithSharedFilter((vas_fir *)existingFilter, x->left, x->right);
        vas_fir_setInitFlag((vas_fir *)x);
#if defined(MAXMSPSDK) || defined(PUREDATA)
        post("vas_fir: %s: use cached filter (segment size %d, offset %d)", name, segmentSize, offset);
#endif
        return;
    }

    vas_fir_setMetaData_manually1(x, length, segmentSize, VAS_IR_DIRECTIONFORMAT_SINGLE, 1, 1, VAS_IR_AUDIOFORMAT_STEREO, VAS_IR_LINEFORMAT_IR, offset, end);
    vas_mem_free(x->metaData.fullPath);
    x->metaData.fullPath = vas_mem_alloc(strlen(name) + 1); // include the null terminator
    strcpy(x->metaData.fullPath, name);
    vas_dynamicFirChannel_prepareFilter(x->left, left+offset, ele, azi);
    vas_dynamicFirChannel_prepareFilter(x->right, right+offset, ele, azi);
    vas_fir_list_addNode(&IRs, vas_fir_listNode_new(x));
    vas_fir_setInitFlag((vas_fir *)x);
#if defined(MAXMSPSDK) || defined(PUREDATA)
    post("vas_fir: %s: new filter from arrays (%d samples, segment size %d, offset %d)", name, (int)length, segmentSize, offset);
#endif
}

void vas_fir_read_impulseFromFile(vas_fir *x, char *fullpath, int segmentSize, int offset, int end)
{
    const char *fileExtension;
    fileExtension = vas_util_getFileExtension(fullpath);
    if(!strcmp(fileExtension, "sofa"))
    {
#ifdef VAS_USE_LIBMYSOFA
        void *filter = vas_fir_readSofa_getMetaData(x, fullpath);

        if(filter)
        {
            if(vas_fir_getInitFlag(x))
            {
#ifndef VAS_USE_MULTITHREADED_LOADING
                vas_fir_list_removeNode1(&IRs, x); // by engine, not by path: a sharer's path is the owner's
#if defined(MAXMSPSDK) || defined(PUREDATA)
                post("vas_fir: %s: replacing previous filter", x->metaData.fullPath);
#endif
#endif
            }
                
            vas_fir *existingFilter = NULL;
#ifndef VAS_USE_MULTITHREADED_LOADING
            existingFilter = vas_fir_list_find1(&IRs, fullpath, segmentSize, offset, end);
#endif
            if(existingFilter != NULL)
            {
                size_t size = strlen(existingFilter->metaData.fullPath);
                vas_mem_free(x->metaData.fullPath);
                x->metaData.fullPath = vas_mem_alloc(size + 1); // include the null terminator
                strcpy(x->metaData.fullPath, existingFilter->metaData.fullPath);
                vas_fir_prepareChannelsWithSharedFilter((vas_fir *)existingFilter, x->left, x->right);
                vas_fir_setInitFlag((vas_fir *)x);
#if defined(MAXMSPSDK) || defined(PUREDATA)
                post("vas_fir: %s: use cached filter (segment size %d)", fullpath, segmentSize);
#endif
                return;
            }
            
            vas_fir_setMultiDirection3DegreeGridResoluion(x, x->metaData.filterLength, segmentSize, offset, end);
            vas_fir_readSofa_getFilter(x, filter);
#ifndef VAS_USE_MULTITHREADED_LOADING
            vas_fir_list_addNode(&IRs, vas_fir_listNode_new(x));
#endif
            vas_fir_setInitFlag((vas_fir *)x);
        }
#else
#if defined(MAXMSPSDK) || defined(PUREDATA)
    post("Sofa not supported for this binary, compile again with VAS_USE_LIBMYSOFA");
#endif
#endif
    }
    
    if(!strcmp(fileExtension, "txt"))
    {
        FILE *file = vas_fir_readText_metaData1((vas_fir *)x, fullpath);
        
        if(file)
        {
            if(vas_fir_getInitFlag(x))
            {
#ifndef VAS_USE_MULTITHREADED_LOADING
                vas_fir_list_removeNode1(&IRs, x); // by engine, not by path: a sharer's path is the owner's
#if defined(MAXMSPSDK) || defined(PUREDATA)
                post("vas_fir: %s: replacing previous filter", x->metaData.fullPath);
#endif
#endif
            }
            
            vas_fir *existingFilter = NULL;
#ifndef VAS_USE_MULTITHREADED_LOADING
            existingFilter = vas_fir_list_find1(&IRs, fullpath, segmentSize, offset, end);
#endif
            if(existingFilter != NULL)
            {
                size_t size = strlen(existingFilter->metaData.fullPath);
                vas_mem_free(x->metaData.fullPath);
                x->metaData.fullPath = vas_mem_alloc(size + 1); // include 1 byte for null terminator
                strcpy(x->metaData.fullPath, existingFilter->metaData.fullPath);
                vas_fir_prepareChannelsWithSharedFilter((vas_fir *)existingFilter, x->left, x->right);
                vas_fir_setInitFlag((vas_fir *)x);
#if defined(MAXMSPSDK) || defined(PUREDATA)
                post("vas_fir: %s: use cached filter (segment size %d)", fullpath, segmentSize);
#endif
                fclose(file);
                return;
            }
#if defined(MAXMSPSDK) || defined(PUREDATA)
            post("vas_fir: %s: new filter from file (segment size %d)", fullpath, segmentSize);
#endif
            
            vas_fir_setAdditionalMetaData(x, segmentSize, offset, end);
            vas_fir_readText_Ir2((vas_fir *)x, file); // move fclose out of this function..
#ifndef VAS_USE_MULTITHREADED_LOADING
            vas_fir_list_addNode(&IRs, vas_fir_listNode_new(x));
#endif
            vas_fir_setInitFlag((vas_fir *)x);
            fclose(file);
        }
        else
        {
#ifdef MAXMSPSDK
            error("Could not open %s", fullpath);
#endif
#ifdef PUREDATA
            pd_error(0, "Could not open %s", fullpath);
#endif
        }
    }
}

