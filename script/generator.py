#!/usr/bin/python

import os
import time
import commands
import sys
import getopt
import re


def splitPoly(poly,width):
    poly = poly.strip().replace("0x","")
    poly = poly.strip().replace("0X","")
    poly_h = 0
    poly_h = 0
    length = len(poly)
    if(width > 64):
        if (length >16):
            poly_l = poly[-16:]
            poly_h = poly[0:length -16]
        else:
            poly_l = poly
            poly_h = 0
    else:
        poly_h = 0
        poly_l = poly

    poly_h = "0x"+str(poly_h)
    poly_l = "0x"+str(poly_l)

    return poly_h,poly_l


def writeJSONfiles(name, width, poly, init, refin, refout, xorout, check, residue):
    name = name.replace('-','_')
    name = name.replace('\\','_')
    name = name.replace('/','_')
    f = open('./models/' + name + ".json", 'w')
    f.write("{\n")
    f.write("  \"name\"    :  \"" + name + "\",\n")
    f.write("  \"width\"   :  " + str(width) + ",\n")
    f.write("  \"poly\"    :  \"" + str(poly) + "\",\n")
    f.write("  \"init\"    :  \"" + str(init) + "\",\n")
    f.write("  \"refin\"   :  " + str(refin) + ",\n")
    f.write("  \"refout\"  :  " + str(refout) + ",\n")
    f.write("  \"xorout\"  :  \"" + str(xorout) + "\",\n")
    f.write("  \"checkstr\":  \"" + str(123456789) + "\",\n")
    f.write("  \"check\"   :  \"" + str(check) + "\",\n")
    f.write("  \"residue\" :  \"" + str(residue) + "\"\n")
    f.write("}\n")
    f.close()


def generateJSONfiles(inputfile):
    print "generating JSON files ..."
    pattern = re.compile(
        'width=(\d+)\s+poly=(0x[0-9a-fA-F]+)\s+init=(0x[0-9a-fA-F]+)\s+refin=(true|false)\s+refout=(true|false)\s+xorout=(0x[0-9a-fA-F]+)\s+check=(0x[0-9a-fA-F]+)\s+residue=(0x[0-9a-fA-F]+)\s+name="([^"]+)"')
    allmodels = []
    counter = 0
    with open(inputfile) as f:
        contents = f.readlines()
        for line in contents:
            if pattern.search(line):
                counter += 1
                result = pattern.search(line)
                modelinfo = {}
                modelinfo["width"] = int(result.group(1))
                modelinfo["poly"] = str(result.group(2))
                modelinfo["init"] = str(result.group(3))
                modelinfo["refin"] = str(result.group(4))
                modelinfo["refout"] = str(result.group(5))
                modelinfo["xorout"] = str(result.group(6))
                modelinfo["check"] = str(result.group(7))
                modelinfo["residue"] = str(result.group(8))
                modelinfo["name"] = str(result.group(9))
                allmodels.append(modelinfo)
    results = sorted(allmodels, key=lambda k: (k['width'], k['name']))
    for result in results:
        writeJSONfiles(result["name"], result["width"], result["poly"], result["init"], result["refin"], result["refout"], result["xorout"], result["check"], result["residue"])


def writeXMLfiles(name, width, poly, init, refin, refout, xorout, check, residue):
    name = name.replace('-','_')
    name = name.replace('\\','_')
    name = name.replace('/','_')
    f = open('./models/' + name + ".xml", 'w')
    f.write("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n")
    f.write("<crcmodel>\n")
    f.write("  <name>" + name + "</name>\n")
    f.write("  <width>" + str(width) + "</width>\n")
    f.write("  <polynomial>" + str(poly) + "</polynomial>\n")
    f.write("  <initvalue>" + str(init) + "</initvalue>\n")
    f.write("  <reflectinput>" + str(refin) + "</reflectinput>\n")
    f.write("  <reflectoutput>" + str(refout) + "</reflectoutput>\n")
    f.write("  <xorout>" + str(xorout) + "</xorout>\n")
    f.write("  <checkstring>123456789</checkstring>\n")
    f.write("  <check>" + str(check) + "</check>\n")
    f.write("  <residue>" + str(residue) + "</check>\n")
    f.write("</crcmodel>\n")
    f.close()


def generateXMLfiles(inputfile):
    print "generating XML files ..."
    pattern = re.compile(
        'width=(\d+)\s+poly=(0x[0-9a-fA-F]+)\s+init=(0x[0-9a-fA-F]+)\s+refin=(true|false)\s+refout=(true|false)\s+xorout=(0x[0-9a-fA-F]+)\s+check=(0x[0-9a-fA-F]+)\s+residue=(0x[0-9a-fA-F]+)\s+name="([^"]+)"')
    allmodels = []
    counter = 0
    with open(inputfile) as f:
        contents = f.readlines()
        for line in contents:
            if pattern.search(line):
                counter += 1
                result = pattern.search(line)
                modelinfo = {}
                modelinfo["width"] = int(result.group(1))
                modelinfo["poly"] = str(result.group(2))
                modelinfo["init"] = str(result.group(3))
                modelinfo["refin"] = str(result.group(4))
                modelinfo["refout"] = str(result.group(5))
                modelinfo["xorout"] = str(result.group(6))
                modelinfo["check"] = str(result.group(7))
                modelinfo["residue"] = str(result.group(8))
                modelinfo["name"] = str(result.group(9))
                allmodels.append(modelinfo)
    results = sorted(allmodels, key=lambda k: (k['width'], k['name']))
    for result in results:
        writeXMLfiles(result["name"], result["width"], result["poly"], result["init"], result[
                      "refin"], result["refout"], result["xorout"], result["check"], result["residue"])


def generateCFile(ifile, ofile):
    print "generating C source file ..."
    pattern = re.compile(
        'width=(\d+)\s+poly=(0x[0-9a-fA-F]+)\s+init=(0x[0-9a-fA-F]+)\s+refin=(true|false)\s+refout=(true|false)\s+xorout=(0x[0-9a-fA-F]+)\s+check=(0x[0-9a-fA-F]+)\s+residue=(0x[0-9a-fA-F]+)\s+name="([^"]+)"')
    allmodels = []
    counter = 0
    with open(ifile) as f:
        contents = f.readlines()
        for line in contents:
            if pattern.search(line):
                counter += 1
                result = pattern.search(line)
                modelinfo = {}
                modelinfo["width"] = int(result.group(1))
                modelinfo["poly"] = str(result.group(2)).strip()
                modelinfo["init"] = str(result.group(3)).strip()
                modelinfo["refin"] = str(result.group(4)).strip()
                modelinfo["refout"] = str(result.group(5)).strip()
                modelinfo["xorout"] = str(result.group(6)).strip()
                modelinfo["check"] = str(result.group(7)).strip()
                modelinfo["residue"] = str(result.group(8)).strip()

                crcname = str(result.group(9))
                if not crcname.startswith("CRC-"+str(modelinfo["width"])):
                    crcname = "CRC-" + str(modelinfo["width"]) + "/" + crcname
                modelinfo["name"] = crcname
                allmodels.append(modelinfo)
    f = open(ofile, 'w')
    f.write("#ifndef __PRE_DEFINED_CRC_ALGORITHMS__\n")
    f.write("#define __PRE_DEFINED_CRC_ALGORITHMS__\n\n\n")
    
    f.write("//*******************************************************************************\n")
    f.write("//***************** This is file is auto generated, do not modify ***************\n")
    f.write("//*******************************************************************************\n\n\n")
    f.write("#include \"crcsolver.h\"\n\n")

    f.write("namespace constants {\n")
    f.write("const CrcParams kPredefinedCrcAlgorithms[] = {\n")
    results = sorted(allmodels, key=lambda k: (k['width'], k['name']))    
    for result in results:
        poly_h,poly_l = splitPoly(result["poly"],result["width"])
        init_h,init_l = splitPoly(result["init"],result["width"])
        xorout_h,xorout_l = splitPoly(result["xorout"],result["width"])
        check_h,check_l = splitPoly(result["check"],result["width"])
        residue_h,residue_l = splitPoly(result["residue"],result["width"])

        # database.emplace("CRC-8",CRCModel{"CRC-8",8,0x07,0x00,false,false,0x00,0xf4});
        #{ "CRC-3-GSM", 3, false, false, 0x0, 0x3, 0x0, 0x0, 0x0, 0x7, 0x0, 0x4, "123456789" },
        f.write('    { "' + result["name"] + '", '
            + str(result["width"]) + ', ' 
            + result["refin"] + ', ' 
            + result["refout"] + ', '             
            + str(poly_h) + ', ' 
            + str(poly_l) + ', '             
            + str(init_h) + ', ' 
            + str(init_l) + ', '             
            + str(xorout_h) + ', ' 
            + str(xorout_l) + ', '                                    
            + str(check_h) + ', ' 
            + str(check_l) + ', '                                    
            + "\"123456789\"" + '},\n')
    f.write("};\n\n")
    f.write("} //namespace constants\n")
    f.write("#endif //__PRE_DEFINED_CRC_ALGORITHMS__\n")
    f.close


def __usage():
    print ''
    print 'This script is used to generate xml files and a c file from a file contains CRC models'
    print 'usage:'
    print 'generator.py [options]'
    print 'Options:'
    print '  -h, --help:    print this help message.'
    print '  -x, --xml:     optional, export xml files or not'
    print '  -i, --input:   required, input file name'
    print '  -c, --cfile:   required, output file'
    print '  -j, --jfile:   optional, output json file or not'
    print ''


def __main(argv):
    try:
        opts, args = getopt.getopt(
            argv[1:], 'hxji:c:j:', ['help', 'xml', 'json','input=', 'cfile='])
    except getopt.GetoptError, err:
        print str(err)
        __usage()
        sys.exit(1)

    generateXML = False
    generateJSON = False
    inputfile = ""
    cfile = ""

    for opt, value in opts:
        if opt in ('-h', '--help'):
            __usage()
            sys.exit(0)
        elif opt in ('-x', '--xml'):
            generateXML = True
        elif opt in ('-j', '--json'):
            generateJSON = True
        elif opt in ('-i', '--input'):
            inputfile = value
        elif opt in ('-c', '--cfile'):
            cfile = value
        else:
            print 'Unhandled option', value
            __usage()
            sys.exit(1)

    if inputfile == "":
        print "No inputfile specified"
        sys.exit(1)

    if cfile == "":
        print "No output c file name specified"
        sys.exit(1)

    if generateXML:
        generateXMLfiles(inputfile)
    if generateJSON:
        generateJSONfiles(inputfile)
    generateCFile(inputfile, cfile)


#/*****************************************************************************
# Entrance
#*****************************************************************************/
if __name__ == '__main__':
    __main(sys.argv)
