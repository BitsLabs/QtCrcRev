SRC=(crcTab             rtab            crcTypesGrpBox          predefinedAlgorithmsRadioButton       algorithmsComboBox                    customAlgorithmRadioButton            paramWidthValueLineEdit          paramPolynomialValueLineEdit               polyNormalRepRadioButton            polyReversedRepRadioButton              polyKoopmanRepRadioButton         polyReciprocalRepRadioButton            paramInitValueLineEdit        directInitRadioButton               nondirectInitRadioButton                paramFinalXorValueLineEdit                  paramCheckValueLineEdit              crcInputRefYes              crcInputRefNo               crcResultRefYes               crcResultRefNo                 crcInputFromFileRadioButton        crcInputFilePathLineEdit       crcCalcOpenFilePushButton        crcDirectInputRadioButton          directInputPlainTextEdit                     crcIgnBoomNo crcIgnBoomYes crcIgnWsNo crcIgnWsYes crcCalcOpenFilePushButton crcViewHexAsciiYes crcViewHexAsciiNo crcCpToClpBtn crcCalcExportToFilePushButton crcGenerateSourceCodePushButton crcResultBEBtn crcResultLEBtn crcResultRawBtn crcResultFld crcShowLutBtn paramCheckValueLineEdit directInitRadioButton paramFinalXorValueLineEdit paramInitValueLineEdit polyKoopmanRepRadioButton polyNormalRepRadioButton nondirectInitRadioButton paramPolynomialValueLineEdit polyReciprocalRepRadioButton polyReversedRepRadioButton paramWidthValueLineEdit customAlgorithmRadioButton predefinedAlgorithmsRadioButton algorithmsComboBox crcCalculatePushButton crcResetPushButton)
DST=(crcCalculatorTab   crcReverseTab   crcAlgorithmsGroupBox  predfinedRadioButton   predefinedAlgorithmsComboBox  customRadioButton     paramWidthValueLineEdit     paramPolyLineEdit          nomalPolyRadioButton     reversedPolyRadioButton    koopmanPolyRadioButton    reciprocalPolyRadioButton  paramInitValueLineEdit   directInitValueRadioButton  nondirectInitValueRadioButton   paramFinalXorValueLineEdit    paramCheckValueLineEdit   reflectInputYesRadioButton  reflectInoutNoRadioButton   reflectOutputYesRadioButton   reflectOutputNoRadioButton     fromFileRadioButton   fromFileLineEdit     crcCalcOpenFilePushButton   directInputRadioButton  directInputPlainTextEdit                   crcInputFromFileRadioButton crcInputFilePathLineEdit crcIgnBoomNo crcIgnBoomYes crcIgnWsNo crcIgnWsYes crcCalcOpenFilePushButton crcViewHexAsciiYes crcViewHexAsciiNo crcCpToClpBtn crcCalcExportToFilePushButton crcGenerateSourceCodePushButton crcResultBEBtn crcResultLEBtn crcResultRawBtn crcResultFld crcShowLutBtn paramCheckValueLineEdit directInitRadioButton paramFinalXorValueLineEdit paramInitValueLineEdit polyKoopmanRepRadioButton polyNormalRepRadioButton nondirectInitRadioButton paramPolynomialValueLineEdit polyReciprocalRepRadioButton polyReversedRepRadioButton paramWidthValueLineEdit customAlgorithmRadioButton predefinedAlgorithmsRadioButton algorithmsComboBox crcCalculatePushButton crcResetPushButton)

srclen=${#SRC[*]}
destlen=${#DEST[*]}

if [ "$srclen" -eq "$destlen" ]; then
    echo "destionation has same number of words as src"
else
    echo "dest has $destlen words, but src has $srclen words"
    exit 1
fi

for index in ${!SRC[*]}
do
#    printf "%4d: %s " $index ${SRC[$index]}
#    printf "%4d: %s\n" $index ${DEST[$index]}
   echo "find . -type f -exec sed -i 's/${SRC[$index]}/${DEST[$index]}/g' {} +"
   find . -type f -exec sed -i "s/${SRC[$index]}/${DEST[$index]}/g" {} +
done
