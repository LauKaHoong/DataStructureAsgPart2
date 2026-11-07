"""Generate implementation documentation and its deterministic workflow diagram."""
from pathlib import Path
from docx import Document
from docx.shared import Inches, Pt, RGBColor
from docx.enum.section import WD_ORIENT
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'Task2_System_Documentation.docx'
HERE = Path(__file__).resolve().parent

# A precise schematic generated from boxes/edges, not a decorative illustration.
im = Image.new('RGB', (1800, 1100), 'white')
draw = ImageDraw.Draw(im)
font = ImageFont.truetype('C:/Windows/Fonts/arial.ttf', 24)
small = ImageFont.truetype('C:/Windows/Fonts/arial.ttf', 21)
def box(cx, cy, width, height, label, color='#EAF1F8', diamond=False):
    x, y = cx-width//2, cy-height//2
    if diamond:
        draw.polygon([(cx,y),(x+width,cy),(cx,y+height),(x,cy)], fill=color, outline='#244560', width=3)
    else:
        draw.rounded_rectangle((x,y,x+width,y+height), radius=12, fill=color, outline='#244560', width=3)
    wrapped, line = [], ''
    for word in label.split():
        candidate = (line + ' ' + word).strip()
        if line and draw.textlength(candidate, font=font) > width-40:
            wrapped.append(line); line=word
        else: line=candidate
    wrapped.append(line)
    lines = '\n'.join(wrapped)
    bounds = draw.multiline_textbbox((0,0), lines, font=font, align='center', spacing=4)
    draw.multiline_text((cx-(bounds[2]-bounds[0])/2, cy-(bounds[3]-bounds[1])/2-4), lines, font=font, fill='#102F46', align='center', spacing=4)
def edge(points, label='', label_at=None):
    draw.line(points, fill='#244560', width=3)
    a,b=points[-2],points[-1]
    if b[1]>a[1]: tip=[b,(b[0]-8,b[1]-13),(b[0]+8,b[1]-13)]
    elif b[1]<a[1]: tip=[b,(b[0]-8,b[1]+13),(b[0]+8,b[1]+13)]
    elif b[0]>a[0]: tip=[b,(b[0]-13,b[1]-8),(b[0]-13,b[1]+8)]
    else: tip=[b,(b[0]+13,b[1]-8),(b[0]+13,b[1]+8)]
    draw.polygon(tip, fill='#244560')
    if label_at: draw.text(label_at,label,font=small,fill='#102F46')
box(870,70,600,90,'TASK 1: register -> PENDING / INTAKE_PENDING')
box(870,220,650,120,'Classify next action (FIFO)',diamond=True)
edge([(870,115),(870,160)])
box(1490,220,460,110,'HOLD: ON_HOLD; investigate, release to PENDING, then reclassify', '#FFF0D6')
edge([(1195,220),(1260,220)],'hold',(1200,185))
box(870,370,650,95,'TASK 2: create valid request -> service PENDING; remove route entry in same commit')
edge([(870,280),(870,322)],'service route',(890,287))
box(250,370,400,95,'Invalid / duplicate / empty: reject; preserve all tables', '#FBE9E7')
edge([(545,370),(450,370)])
box(870,520,620,120,'Staff confirms next request?',diamond=True)
edge([(870,417),(870,460)])
box(250,520,400,95,'No: request stays PENDING; no queue removal', '#FFF0D6')
edge([(560,520),(450,520)],'no',(490,485))
box(1500,520,460,110,'TASK 3 PENDING: assign suitable resource. Not implemented; manual mode is explicit.', '#FFF0D6')
edge([(1180,520),(1270,520)],'future integration',(1190,447))
box(870,675,650,100,'Service PROCESSING; delivery -> OUT_FOR_DELIVERY; other parcel statuses unchanged')
edge([(870,580),(870,625)],'yes',(890,590))
box(870,825,620,115,'Verified service outcome?',diamond=True)
edge([(870,725),(870,767)])
box(300,1010,520,120,'Success: COMPLETED + COLLECTED; return service RETURNED + parcel RETURNED', '#E7F3E8')
box(900,1010,520,120,'Special handling COMPLETED: READY_FOR_COLLECTION / COLLECTION or PROCESSING / DELIVERY', '#E7F3E8')
box(1500,1010,500,120,'Cancel / failed delivery: CANCELLED; parcel unchanged; requeue service route. Retry creates new request.', '#FFF0D6')
edge([(560,825),(300,825),(300,950)])
edge([(870,882),(870,950)])
edge([(1180,825),(1500,825),(1500,950)])
diagram = HERE / 'task2_workflow.png'
im.save(diagram)

doc = Document()
sec = doc.sections[0]
sec.orientation = WD_ORIENT.LANDSCAPE
sec.page_width, sec.page_height = Inches(11.69), Inches(8.27)
sec.top_margin = sec.bottom_margin = Inches(.6)
sec.left_margin = sec.right_margin = Inches(.65)
normal = doc.styles['Normal']
normal.font.name = 'Calibri'; normal.font.size = Pt(10)
normal.paragraph_format.space_after = Pt(6)
for name in ['Title','Heading 1','Heading 2']:
    doc.styles[name].font.name = 'Calibri'
    doc.styles[name].font.color.rgb = RGBColor.from_string('173E5C')
header = sec.header.paragraphs[0]
header.text = 'APU SMART CAMPUS  |  TASK 2 IMPLEMENTATION'
header.style = 'Caption'
footer = sec.footer.paragraphs[0]
footer.text = 'Implementation reference • 8 November 2026                                         Page '
field=OxmlElement('w:fldSimple'); field.set(qn('w:instr'),'PAGE'); footer._p.append(field)

def p(text): doc.add_paragraph(text)
def h(text): doc.add_heading(text,1)
def table(headers, rows):
    t=doc.add_table(rows=1, cols=len(headers)); t.style='Light Shading Accent 1'
    t.autofit=False
    for c,label in zip(t.rows[0].cells,headers): c.text=label
    repeat=OxmlElement('w:tblHeader'); t.rows[0]._tr.get_or_add_trPr().append(repeat)
    for values in rows:
        cells=t.add_row().cells
        for c,value in zip(cells,values): c.text=str(value)
    for row in t.rows:
        no_split=OxmlElement('w:cantSplit'); row._tr.get_or_add_trPr().append(no_split)
        for c in row.cells:
            c.width=Inches(10.39/len(headers))
            for para in c.paragraphs:
                para.paragraph_format.space_after=Pt(3)
                for run in para.runs: run.font.size=Pt(9)
    doc.add_paragraph()

doc.add_heading('Smart Campus Parcel Services',0)
doc.add_heading('Task 2 • Implementation and Transition Reference',1)
p('C++ prototype | Pipe-separated TXT persistence | Custom linked list and priority queue')
p('This document describes the delivered source code, not a proposed design. Task 1 and Task 2 are connected. No Task 3 source exists in the supplied workspace; its resource allocation/release calls remain inline integration points. No new parcel status or route was introduced.')
table(['Delivered','Not implemented / not claimed'],[
('Five service types; request creation, ordering, start, completion, cancellation, failed delivery, re-delivery; search/history; three-table recovery.','Task 3 resource selection, availability, assignments, counters and utilisation. Staff explicitly confirms manual processing; resources.txt is untouched.'),
('Request.hpp was implemented first; feature files share one ServiceModule instance.','No login subsystem: the console is assumed to be operated by authorised campus staff. Recipient ID is checked for handover, not authenticated against an external identity service.')])
p('Reading order: 1 Overview • 2 Files and columns • 3 Parcel states • 4 Service states • 5 Routes • 6 Interactions and examples • 7 Workflow • 8 Implementation and testing • 9 Operating limits')
doc.add_page_break()
h('1. System overview')
p('Task 1 owns parcel records in a custom BST and intake/route queues. Task 2 owns service records in a custom linked list. Its sorted linked priority queue references only Pending requests. Task 3 will own resources, but is not implemented or simulated as an allocator in this delivery.')
p('A parcel is registered, sorted into an appropriate route, and accepted into a service request. Acceptance removes the route entry in the same recoverable commit that creates the request. The next request is chosen by ascending priority, then earliest requestDateTime, then creationSequence. A staff-confirmed start marks it Processing. Completion or cancellation updates the service and the appropriate parcel/route information together.')
table(['Service type','Priority','Purpose'],[
('SPECIAL_HANDLING','1','Handle fragile/special parcels before their collection or delivery stage.'),('RETURN_TO_SENDER','2','Dispatch an expired/unclaimed parcel back to its sender.'),('CAMPUS_DELIVERY','3','Deliver on campus when requested or for large parcels.'),('RE_DELIVERY','3','A new request following a recorded failed delivery attempt.'),('RECIPIENT_COLLECTION','4','Verify the recipient and record counter collection.')])
p('Special handling takes precedence because the parcel needs extra care; returns follow, then deliveries and routine collection. Equivalent conditions use timestamp and sequence so selection is deterministic. Strict priority can delay lower priorities; no ageing policy is implemented.')
p('Menu: Create a Service Request; View and Search; Process; Cancel; Failed Delivery and Re-delivery; Back. Loading and saving are automatic. Search includes closed records. Preview does not start or remove a request.')
h('2. TXT files, fields and persistence')
p('All four tables use a header row, one record per line and | separators. Empty optional fields remain empty. Pipes and newlines are not allowed inside entered values. The default database folder is Database; main.exe also accepts its path as the first argument. TXT storage persists data; it does not replace the required custom data structures.')
table(['TXT file','Stored information','Read by / when','Written by / when'],[
('parcels.txt','Master parcel records (8 columns).','IntakeModule::loadDatabase at startup after recoverIntake.','IntakeModule::saveDatabase after Task 1 mutations and Task 2 commitServiceChange.'),
('parcel_routes.txt','Parcel ID, route label, queue position. Includes intake order.','IntakeModule::loadDatabase at startup.','IntakeModule::saveDatabase after registration, routing, status updates, handover, cancellation, onward routing or deletion.'),
('service_requests.txt','All active and closed requests (12 columns).','ServiceModule::loadRequests at startup, after IntakeModule recovery/loading.','ServiceModule::serialize builds the table; commit -> IntakeModule::commitServiceChange -> saveDatabase writes it with parcel/route tables.'),
('resources.txt','Resource identity/type/location/status, current request and transaction count (6 columns).','No Task 1/2 function reads it. Reserved for Task 3.','No Task 1/2 function writes it. Resource operations remain pending.')])
table(['Table','Exact columns in order'],[
('parcels.txt','parcel_id | recipient_id | recipient_name | delivery_company | parcel_type | arrival_datetime | parcel_status | delivery_requested'),
('parcel_routes.txt','parcel_id | route | queue_position'),
('resources.txt','resource_id | resource_type | location | resource_status | current_request_id | transactions_handled')])
table(['service_requests.txt column','Meaning and validation'],[
('request_id','Generated REQ-0001, REQ-0002, …; unique; numeric suffix equals creation_sequence. No editing of IDs.'),
('parcel_id','Existing master parcel; all history retains this reference. Referenced parcels cannot be deleted through integrated Task 1.'),
('recipient_id / recipient_name','Copied from the parcel; validate using existing recipient/name rules. Active request must match current parcel identity.'),
('service_type','One of the five ServiceType values in section 1.'),('priority','1–4; must equal the agreed service-type priority.'),
('request_datetime','YYYY-MM-DD HH:MM:SS; cannot predate arrival or an earlier service closure for the same parcel. Minute input is normalized with :00.'),
('creation_sequence','Positive unsigned integer; unique; next maximum + 1; overflow rejected. Closed history preserves the maximum.'),
('request_status','PENDING, PROCESSING, COMPLETED, CANCELLED or RETURNED.'),
('started_datetime','Empty for Pending; required for Processing/Completed/Returned; optional for Cancelled if cancelled before start.'),
('closed_datetime','Required only for terminal requests. Cannot predate creation or start.'),
('outcome_reason','Empty for active requests; nonblank for closed requests. Maximum 240 characters; pipes/newlines rejected. Failed delivery stores the prefix Delivery failed: followed by the reason.')])
p('Parcel types are STANDARD_PARCEL, LARGE_PARCEL, FRAGILE_PARCEL, DOCUMENT and SPECIAL_HANDLING_PARCEL. Delivery flag is 0/1. Parcel timestamps accept minute or second precision and save with seconds. Route positions are consecutive from 1 in each route; rows must appear in increasing position order within each route. Duplicate queue membership, missing parcel references, invalid enums and malformed rows stop startup.')
p('Every successful Task 2 mutation rewrites the three complete tables, even where some values are unchanged. No resource table is included. The program first writes .next snapshots, then publishes intake.transaction via intake.transaction.prepared. Marker content with-services tells recoverIntake to replay all three snapshots using .commit replacement files. Task 1-only commits replay two tables. Prepared snapshots remain for repeatable recovery; they are application-owned support files, not extra TXT tables.')
p('DatabaseReader handles file access/header/field counts. ServiceModule validates values and relationships. DatabaseHelper::replaceFile handles replacement. Malformed startup data is rejected rather than saved over. A save failure is fatal to the current session; restart reloads or completes an already prepared transaction. Do not continue using changed memory after a storage exception.')
h('3. Parcel status meanings and transitions')
table(['Parcel status','Meaning in this implementation'],[
('RECEIVED','Defined arrival state. Normal registerParcel persists PENDING directly, so RECEIVED is not normally written by registration.'),
('PENDING','Waiting for Task 1 FIFO intake processing, including parcels released from hold.'),
('PROCESSING','Intake has selected a next action; typically awaiting/undergoing delivery preparation, special handling or return.'),
('READY_FOR_COLLECTION','Parcel may be collected. A corresponding service can still be Pending or Processing.'),
('OUT_FOR_DELIVERY','Delivery has been dispatched/started. Retained after a failed attempt because there is no waiting-retry status in the existing enum.'),
('COLLECTED','Terminal successful recipient handover. Existing Task 1 also uses it for successful campus delivery/re-delivery.'),
('RETURNED','Terminal return to sender.'),('MISSING','Terminal reported-missing state under existing rules; it is not recoverable via normal status changes.'),
('CANCELLED','Terminal parcel cancellation, distinct from cancelling a service request.'),('ON_HOLD','Investigation required. No new service can be created from HOLD.')])
p('Table notation: P = parcels.txt; Q = parcel_routes.txt; S = service_requests.txt. “Task 1” transitions require no active service; the integrated guard rejects them while a request is active. No enum definitions were changed. Unlisted state changes are rejected by the existing status rules.')
parcel_rows=[
('New registration','Valid unique parcel; registerParcel','PENDING','Insert BST record and enqueue INTAKE_PENDING.','P + Q'),
('RECEIVED','Staff changes status to Pending','PENDING','Join intake queue.','P + Q'),
('RECEIVED','Staff cancels parcel','CANCELLED','Remove any queue entries.','P + Q'),
('RECEIVED','Staff reports missing','MISSING','Remove any queue entries.','P + Q'),
('PENDING','processNext selects FIFO head','PROCESSING','Classify next action; delivery/special/return remain Processing. Direct manual Pending -> Processing is blocked to avoid an unassigned route.','P + Q'),
('PENDING','Staff places on hold','ON_HOLD','Remove from intake; enqueue HOLD.','P + Q'),
('PENDING','Staff cancels parcel','CANCELLED','Remove from intake/routes.','P + Q'),
('PENDING','Staff reports missing','MISSING','Remove from intake/routes.','P + Q'),
('PROCESSING','Classifier chooses collection; staff selects readiness; or special handling completes for collection','READY_FOR_COLLECTION','Enqueue COLLECTION. Special handling request becomes Completed.','P + Q; + S for service completion'),
('PROCESSING','Delivery/re-delivery request starts; or staff marks dispatched without an active service','OUT_FOR_DELIVERY','Task 2 request becomes Processing with no lane entry; Task 1 manual dispatch enqueues DELIVERY.','P + Q; + S for service start'),
('PROCESSING','Return service dispatch confirmed; or staff records return','RETURNED','Remove routes; service becomes Returned when operated by Task 2.','P + Q; + S for service return'),
('PROCESSING','Invalid-data classification or staff hold','ON_HOLD','Enqueue HOLD; investigate before release.','P + Q'),
('PROCESSING','Staff cancels parcel','CANCELLED','Remove routes.','P + Q'),
('PROCESSING','Staff reports missing','MISSING','Remove routes.','P + Q'),
('ON_HOLD','Staff releases hold','PENDING','Remove HOLD; join intake tail; classify again when selected.','P + Q'),
('ON_HOLD','Staff records direct return','RETURNED','Remove HOLD. No service is fabricated.','P + Q'),
('ON_HOLD','Staff cancels parcel','CANCELLED','Remove HOLD.','P + Q'),
('ON_HOLD','Staff reports missing','MISSING','Remove HOLD.','P + Q'),
('READY_FOR_COLLECTION','Collection service completes with matching recipient ID; or staff directly records collection','COLLECTED','Remove routes; service Completed when Task 2 performs handover.','P + Q; + S for service completion'),
('READY_FOR_COLLECTION','Staff records direct return','RETURNED','Remove routes; only when no active service.','P + Q'),
('READY_FOR_COLLECTION','Staff reports missing','MISSING','Remove routes; only when no active service.','P + Q'),
('OUT_FOR_DELIVERY','Delivery/re-delivery completes with matching recipient ID; or staff records successful handover','COLLECTED','Service Completed; no DELIVERED status is invented.','P + Q; + S for service completion'),
('OUT_FOR_DELIVERY','Staff records direct return','RETURNED','Remove routes; only when no active service.','P + Q'),
('OUT_FOR_DELIVERY','Staff reports missing','MISSING','Remove routes; only when no active service.','P + Q'),
('PROCESSING','Special handling finishes and onward delivery is required','PROCESSING (unchanged)','Special service Completed; enqueue DELIVERY.','P + Q + S'),
('Eligible existing status','Create request, preview, collection/special/return start, or cancel service','Unchanged','Create/start/cancel service; create removes lane, cancellation requeues lane. Preview writes nothing.','P + Q + S, except preview'),
('OUT_FOR_DELIVERY','Record failed delivery; create/start retry','OUT_FOR_DELIVERY (unchanged)','Failed request Cancelled; DELIVERY queue restored, then removed when retry request is created.','P + Q + S'),
('COLLECTED / RETURNED / MISSING / CANCELLED','Any attempted status change','Rejected','Terminal states cannot transition. Referenced parcels cannot be deleted.','None'),
('Any','Unlisted transition, invalid ID, same-state Task 1 update or active-service guard','Rejected','Return explanatory message; no save. Intentional same-state Task 2 commits remain valid.','None')]
table(['Current Parcel Status','Condition / Event','New Parcel Status','Action Taken','TXT File Updated'],parcel_rows)
p('Task 1 detail editing is still restricted to Received/Pending/On Hold, with an additional active-service lock. Arrival time cannot change once service history references the parcel. Normal deletion remains terminal-only, and the history reference guard additionally prevents deleting a referenced parcel. Cancelling a request does not cancel its parcel.')
h('4. Service status meanings and transitions')
table(['Service status','Meaning / queue membership'],[
('PENDING','Created and waiting; belongs to the priority queue. Counts as active.'),('PROCESSING','Started after explicit staff confirmation in this prototype; absent from pending queue. Counts as active.'),
('COMPLETED','Successful collection/delivery/re-delivery or completed special handling. Retained in history.'),('CANCELLED','Service cancelled before/during processing, including a failed delivery attempt. Retained in history.'),('RETURNED','A Return to Sender service has actually been dispatched. Retained in history.')])
table(['Current Service Status','Condition / Event','New Service Status','Effect on Parcel','TXT File Updated'],[
('No request','Valid eligible front-of-route parcel; no active request','PENDING','Status unchanged; remove route entry. Generate unique ID/sequence.','P + Q + S'),
('PENDING','Preview / search / list','PENDING','No change.','None'),
('PENDING','Next by priority/time/sequence; staff confirms','PROCESSING','Delivery types -> Out for Delivery; collection/special/return unchanged. Set start time and leave queue.','P + Q + S'),
('PENDING','Staff declines; no resource integration available','PENDING','No change; remains queue head. Real resource availability is not checked.','None'),
('PENDING','Valid cancellation reason','CANCELLED','Keep parcel status; requeue matching route. Close timestamp/reason recorded.','P + Q + S'),
('PROCESSING','Verified collection/delivery/re-delivery completion','COMPLETED','Parcel -> Collected; no queue entry.','P + Q + S'),
('PROCESSING','Special handling actually completed','COMPLETED','Parcel -> Ready for Collection + COLLECTION, or stays Processing + DELIVERY. Next service requires a new request.','P + Q + S'),
('PROCESSING','Return dispatch confirmed','RETURNED','Parcel -> Returned; terminal, no queue.','P + Q + S'),
('PROCESSING','Cancellation reason supplied','CANCELLED','Keep parcel status; requeue corresponding service route. Resource release remains pending Task 3.','P + Q + S'),
('PROCESSING (delivery types only)','recordFailedDelivery with valid reason','CANCELLED','Keep Out for Delivery; enqueue DELIVERY; record Delivery failed: reason.','P + Q + S'),
('CANCELLED failed attempt','createRedelivery validates latest failure, started time, parcel status, route-front and chronology','Old request stays CANCELLED; new request PENDING','Keep Out for Delivery; remove DELIVERY queue entry; preserve old history.','P + Q + S'),
('COMPLETED / CANCELLED / RETURNED','Attempt start, re-complete or re-cancel same record','Rejected','No parcel/route change.','None'),
('Any applicable state','Unknown ID, invalid reason/date, recipient mismatch, missing/ineligible parcel, completion before start','Rejected','No mutation. Corrupt persisted state instead stops startup.','None')])
p('There is deliberately no generic menu to set arbitrary service statuses. Service type, recipient snapshot, ID and sequence do not change after creation. Start/completion/cancellation methods enforce lifecycle rules. A cancelled request leaves the active collection but remains in the request list and TXT history.')
h('5. Parcel routes and their transitions')
p('ParcelRoute defines COLLECTION, DELIVERY, SPECIAL_HANDLING, RETURN and HOLD (C++ constants have the ROUTE_ prefix). INTAKE_PENDING is an existing persistence label for the separate intake queue, not an additional ParcelRoute enum. “No lane entry” below means Task 2 owns the work or the parcel is terminal; it is not a new route.')
table(['Route / queue','Purpose and selection'],[
('INTAKE_PENDING','New registrations and hold releases wait FIFO for processNext.'),('COLLECTION','Default route for standard/document parcels without delivery requirement; also follows completed special handling when delivery is not needed.'),
('DELIVERY','Recipient requested delivery or parcel is large; also special-handling onward delivery and cancelled/failed delivery requests.'),('SPECIAL_HANDLING','Fragile or special-handling parcel, unless expired or invalid data takes precedence.'),
('RETURN','Valid parcel whose arrival is more than 7 calendar days earlier than processing date.'),('HOLD','Invalid parcel data during classification or explicit hold. Not accepted into a service.')])
p('Classifier precedence is exact: (1) invalid record -> HOLD; (2) waited > 7 calendar days -> RETURN; (3) fragile/special -> SPECIAL_HANDLING; (4) delivery requested -> DELIVERY; (5) large parcel -> DELIVERY; (6) otherwise COLLECTION. Exactly 7 days does not trigger return. Classification occurs during intake processing, not automatically as time passes in another lane.')
table(['Current Parcel Route','Condition / Event','New Parcel Route','Related Parcel / Service Status','Action Taken'],[
('None','New parcel registered','INTAKE_PENDING','Parcel Pending; no request','Append to intake queue.'),('INTAKE_PENDING','Valid data and no special/delivery/age rule','COLLECTION','Parcel Ready for Collection; no request','Process FIFO and enqueue collection.'),
('INTAKE_PENDING','Delivery requested or large, after higher rules','DELIVERY','Parcel Processing; no request','Enqueue delivery.'),('INTAKE_PENDING','Fragile/special, not expired','SPECIAL_HANDLING','Parcel Processing; no request','Enqueue handling.'),('INTAKE_PENDING','Waited more than 7 days','RETURN','Parcel Processing; no request','Enqueue return.'),('INTAKE_PENDING','Record fails validation','HOLD','Parcel On Hold; no request','Investigate; user-entered invalid registrations are rejected earlier.'),
('HOLD','Staff releases investigation hold','INTAKE_PENDING','Parcel Pending','Rejoin FIFO; reclassify later.'),('Any nonterminal lane','Staff puts eligible parcel on hold, no active request','HOLD','Parcel On Hold','Remove old lane and enqueue HOLD.'),
('COLLECTION / DELIVERY / SPECIAL_HANDLING / RETURN','createFromRoute accepts front parcel','No lane entry','Parcel unchanged; request Pending','One commit removes lane and creates request.'),('DELIVERY','createRedelivery accepts front parcel after failed attempt','No lane entry','Parcel Out for Delivery; new request Pending','One commit removes lane; old failed request retained.'),
('No lane entry','Service starts','No lane entry','Request Processing; delivery parcel Out for Delivery','No new route is assigned during service work.'),('No lane entry','Collection/delivery/re-delivery completes','No lane entry','Parcel Collected; request Completed','Terminal parcel; history retained.'),('No lane entry','Return service dispatched','No lane entry','Parcel Returned; request Returned','Terminal parcel; history retained.'),
('No lane entry','Special handling complete; deliveryRequested false and not large','COLLECTION','Parcel Ready for Collection; special request Completed','Skip original type classifier; permit new collection service.'),('No lane entry','Special handling complete; delivery requested or large','DELIVERY','Parcel Processing; special request Completed','Permit new delivery service; no repeated special-handling loop.'),
('No lane entry','Collection request cancelled','COLLECTION','Parcel Ready for Collection; request Cancelled','Append to route tail.'),('No lane entry','Delivery/re-delivery cancelled or failed','DELIVERY','Parcel Processing or Out for Delivery; request Cancelled','Append to tail; a failed Processing delivery may create Re-delivery.'),('No lane entry','Special/return request cancelled','SPECIAL_HANDLING / RETURN','Parcel Processing; request Cancelled','Append to matching route tail.'),
('Delivery/special/return lane','Task 1 manually marks Ready for Collection, without active request','COLLECTION','Parcel Ready for Collection','Remove old lane, enqueue collection.'),('Processing lane','Task 1 manually marks Out for Delivery, without active request','DELIVERY','Parcel Out for Delivery','Remove old lane, enqueue delivery.'),
('Any lane','Parcel becomes terminal through permitted operation','No lane entry','Collected / Returned / Missing / Cancelled','Remove parcel from all queues.'),('Any','Empty lane, invalid route, HOLD service request, duplicate active request','Unchanged','Unchanged','Reject; no TXT update.')])
h('6. Interaction rules and worked examples')
p('Parcel status answers “what stage is this physical parcel in?” Service status answers “what happened to this particular work request?” A route entry answers “which queue currently owns the next action?” These are related but not interchangeable. A Ready for Collection parcel can have a Pending service request; its route row has already been removed because service owns the next action.')
table(['Example','Actual sequence'],[
('Collection','Task 1: Pending -> Processing -> Ready for Collection, COLLECTION. Task 2 create: request Pending, remove lane. Confirm start: request Processing, parcel unchanged. Wrong recipient ID: rejected. Correct ID and confirmed completion: request Completed, parcel Collected.'),
('Special handling followed by delivery','Fragile parcel with deliveryRequested=1 routes to SPECIAL_HANDLING. Complete its Processing special request: request Completed, parcel stays Processing, DELIVERY lane added. Create a new Campus Delivery request; start -> Out for Delivery; verified completion -> Collected.'),
('Failed delivery and retry','Delivery start: request Processing, parcel Out for Delivery. Failed attempt: old request Cancelled with reason, parcel unchanged, DELIVERY lane restored. When it reaches route front, createRedelivery makes a fresh Pending request. Start and verified completion produce Completed/Collected. Old request is never reopened.'),
('Missing parcel during service','Task 1 rejects status changes while service is active. Cancel the service first; its lane is restored. Task 1 can then mark the parcel Missing through its existing permitted transition; all lane entries are removed. Service history is retained, and deleting its referenced parcel is blocked.'),
('Unavailable staff/resource','Without Task 3 there is no resource availability check. Declining explicit staff confirmation leaves the request Pending. Once Task 3 exists, assignment failure must replace that decision and also leave Pending; that resource-dependent behavior is not tested here.'),
('Invalid persisted data','Malformed row, invalid enum/priority/timestamp, duplicate active request or missing/incompatible parcel causes startup failure. No automatic “repair” that discards data is performed.'),
('Save interrupted after first replacement','The with-services journal causes startup to replay prepared parcel, route and request files before loading any module. This prevents an orphan handover. A prepared operation can finish on restart even if its success message was not displayed.')])
p('Normal cancellation preserves the parcel status and restores its matching lane. Failed delivery is represented by Cancelled plus an outcome-reason prefix because the required schema has no Failed status. Its Out for Delivery parcel status is deliberately retained; the closed request and DELIVERY lane indicate that it is waiting for another attempt. There is no automatic re-delivery creation and no arbitrary middle-of-lane removal.')
p('Invalid timestamps or close times earlier than start are rejected. IDs are not accepted from users for new requests. Priority is derived from service type. The list retains terminal requests, preventing ID reuse across restarts. Manual edits to the TXT files during execution are unsupported.')
doc.add_page_break()
h('7. Complete workflow flowchart')
p('Blue/green boxes are implemented. Amber Task 3 box is pending integration, not an allocated resource. The failure/cancellation branch also applies to a Pending request before it starts. Each successful Task 2 mutation commits P + Q + S; resources.txt is untouched.')
doc.add_picture(str(diagram), width=Inches(9.4))
doc.add_page_break()
h('8. Source structure and validation evidence')
table(['File / group','Implemented responsibility'],[
('shared/Request.hpp','ServiceType, RequestStatus, all 12 request fields, key conversion, priority mapping, activity and ordering comparison.'),('RequestList.hpp / RequestPriorityQueue.hpp','Custom owned history list and sorted pending-reference queue. No prohibited STL container substitutes.'),('ServiceModule.hpp / .cpp','One shared instance; menu, eligibility, sequence generation, timestamps and service guards.'),('ServiceCreate.cpp','Route-front request creation with duplicate/eligibility checks.'),('ServiceView.cpp','Ordered active requests, search, closed history and details.'),('ServiceProcess.cpp','Preview, confirmed start, recipient checks, completion and special-handling onward routes.'),('ServiceCancel.cpp / ServiceRedelivery.cpp','Cancellation, failed attempt and validated new retry request.'),('ServicePersistence.cpp','Header/value/lifecycle/reference validation, TXT serialization and coordinated commit.'),('Task 1 integration changes','IntakeModule.hpp/.cpp and IntakePersistence.hpp: shared directory access, active/history guards, route consistency, service commit and three-file recovery. Existing enums/StatusRules remain unchanged.'),('main.cpp / .vscode/tasks.json','Construct/connect Task 2 once; menu option 2; compile all feature sources.'),('tests/ServiceModuleTest.cpp','Isolated assert-based lifecycle, routing, persistence and failure checks.')])
p('The custom queue has O(n) insertion and removal by ID and O(1) peek. Request-list lookup is O(n). Full-table serialization is O(n) in records plus parcels/queues; this is suitable for the assignment prototype. Bulk reconstruction by repeated sorted insertion may be O(n²). No extra abstraction or resource module was introduced.')
table(['Requirement / test group','Verified result'],[
('Build','Application and tests compile with g++ -std=c++11 -Wall -Wextra -pedantic.'),('Create / active / lookup','Empty collections and invalid IDs rejected; request creation removes route; duplicate active work prevented; closed history retained.'),('Selection','Higher priority first; equal priority uses earlier timestamp; identical timestamps use sequence. Ordering survives reload.'),('Collection','Start confirmation enforced; completion before start rejected; wrong recipient rejected; successful handover -> Completed/Collected.'),('Delivery and re-delivery','Dispatch -> Out for Delivery; failed attempt -> Cancelled and DELIVERY; new Re-delivery -> successful Completed/Collected.'),('Special handling','Both onward collection and onward delivery routes tested; no repeat-classification loop.'),('Return','Old parcel classifier selects RETURN; successful return service -> Returned/Returned.'),('Cancellation','Pending and Processing cancellation restore appropriate route; bad reason and repeated terminal operations rejected.'),('Task 1 compatibility','Active-service detail/status guards and history deletion guard; hold/release; blocked manual Pending->Processing; manual readiness fixes route; Missing clears lane and remains terminal.'),('Persistence','Registration/route/request changes survive reconstruction. Pending and Processing request states restore correctly.'),('Recovery','Deliberately corrupted live tables recovered from a simulated with-services prepared transaction.'),('Write failure','Blocked service snapshot write leaves original request table empty and parcel in its route on restart.'),('Malformed data','Rejected malformed width, duplicate IDs, duplicate active parcel, wrong priority, unknown status, missing start time and missing parcel reference.'),('Live data protection','Tests use new temporary directories. No service test operates on the supplied sample databases.')])
p('The test executable requires a disposable directory and writes its own fixtures. Its failure mode additionally requires service_requests.txt.next to be a directory to force a failed preparation write. See the task2_service README for build/run guidance. Tests do not implement or substitute an allocator; startNext(true) explicitly exercises the staff-confirmed mode.')
table(['Not testable yet','Reason'],[
('Resource suitability, availability, occupied/unavailable/maintenance resources','Task 3 implementation is absent.'),('Assignment/release and transaction-count updates','Inline call sites exist, but resources.txt is untouched.'),('Resource failure during processing and reassignment','Requires Task 3 notifications and coordinated resource persistence.'),('End-to-end four-table commit with resources','Current recovery covers P/Q/S only; adding a real resource update requires extending the same coordination.'),('Real staff authentication','The prototype assumes authorised staff console access; it has no login system.')])
h('9. Operating limits and handoff')
p('Run a single application instance. Do not edit TXT files while it runs. All module storage failures stop main; restart before further operations. Recovery covers process interruption, not guaranteed power-loss durability or concurrent writers. Keep application-owned .next/transaction files during recovery.')
p('Task 3 was not implemented. Inline TODO sites mark resource assignment, successful release, cancellation release and the main-menu entry. Proposed resource function names are identified because no Task 3 function declarations exist to review. The console does not display implementation-status notices. Once supplied, wire the actual API at those sites and coordinate resource writes with the commit; do not simply perform an independent resource save before the parcel/request transaction.')
p('For demonstration, select Task 1 to register/process a parcel, Task 2 to create from its route, preview/start with explicit staff confirmation, then complete with the correct recipient ID when applicable. Exit and restart to verify the saved result. Successful delivery is labelled Collected by the existing parcel enum; the request type and outcome distinguish delivery from counter collection.')
p('Documentation generation: python-docx plus a deterministic programmatic flowchart. The package XML and expected tables are validated programmatically. Microsoft Word visual pagination is not automatically verified in this environment.')
doc.save(OUT)
print(OUT)
print(f'Tables: {len(doc.tables)}; paragraphs: {len(doc.paragraphs)}')
