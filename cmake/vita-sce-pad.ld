/* vita-elf-create appends its SCE import/export tables after the code segment;
   keep at least 4 KB free before the data segment or the link fails. */
SECTIONS
{
  . = . + 0x1000;
}
INSERT AFTER .eh_frame;
